#include "macroArgAnalysis.h"

#include "clang/Lex/Lexer.h"
#include "clang/Lex/Token.h"
#include "llvm/ADT/ArrayRef.h"

// Replaces parameter-name identifiers in a token sequence with their bound
// values from the current call's argument map
static std::vector<Token> resolveTokenSeq(const std::vector<Token> &Toks,
                                          const ArgBindings &bindings) {
  std::vector<Token> result;
  result.reserve(Toks.size() * 2);
  for (const Token &t : Toks) {
    if (t.is(tok::identifier)) {
      std::string name = t.getIdentifierInfo()->getName().str();
      auto it = bindings.find(name);
      if (it != bindings.end()) {
        result.insert(result.end(), it->second.begin(), it->second.end());
        continue;
      }
    }
    result.push_back(t);
  }
  return result;
}

// Returns the MacroInfo* for a function-like macro call if the token sequence
// starts with `identifier(`, nullptr otherwise
static MacroInfo *isMacroCall(const std::vector<Token> &Toks,
                              Preprocessor &PP) {
  if (Toks.size() < 2) {
    return nullptr;
  }

  if (!Toks[0].is(tok::identifier)) {
    return nullptr;
  }

  if (Toks[1].isNot(tok::l_paren)) {
    return nullptr;
  }

  IdentifierInfo *II = Toks[0].getIdentifierInfo();
  if (!II) {
    return nullptr;
  }

  MacroDefinition MD = PP.getMacroDefinition(II);
  if (!MD) {
    return nullptr;
  }

  MacroInfo *MI = MD.getMacroInfo();
  if (!MI || !MI->isFunctionLike()) {
    return nullptr;
  }

  return MI;
}

// Extracts raw macro arguments from token stream, handles nested parentheses
// and commas, updates endIdx to the position after closing ')'
static std::vector<std::vector<Token>>
parseRawMacroArgs(const ArrayRef<Token> BodyToks, int startIdx, int &endIdx) {
  std::vector<std::vector<Token>> rawArgs;

  int i = startIdx + 1; // skip macro name

  // No '(' -> not a function-like macro invocation
  if (i >= (int)BodyToks.size() || BodyToks[i].isNot(tok::l_paren)) {
    endIdx = i;
    return rawArgs;
  }

  i++; // skip '('

  std::vector<Token> current;
  int depth = 1; // tracks nested parentheses

  while (i < (int)BodyToks.size() && depth > 0) {
    const Token &T = BodyToks[i];

    if (T.is(tok::l_paren)) {
      // Enter nested expression
      depth++;
      current.push_back(T);

    } else if (T.is(tok::r_paren)) {
      // Close nesting level
      depth--;

      if (depth == 0) {
        // End of full argument list
        rawArgs.push_back(current);
        current.clear();
      } else {
        current.push_back(T);
      }

    } else if (T.is(tok::comma) && depth == 1) {
      // Top-level comma separates arguments
      rawArgs.push_back(current);
      current.clear();

    } else {
      current.push_back(T);
    }

    i++;
  }

  // Position after ')'
  endIdx = i;
  return rawArgs;
}

// Parses macro arguments from BodyToks starting at startIdx, resolves them
// through current bindings, and returns param→tokens map
static ArgBindings extractAndBind(const MacroInfo *NestedMI,
                                  const ArrayRef<Token> BodyToks, int startIdx,
                                  const ArgBindings &bindings, int &endIdx) {
  ArgBindings result;

  // Extract raw arguments + end position
  std::vector<std::vector<Token>> rawArgs =
      parseRawMacroArgs(BodyToks, startIdx, endIdx);

  unsigned numNamedParams = NestedMI->getNumParams();

  for (unsigned p = 0; p < numNamedParams && p < rawArgs.size(); p++) {
    std::string paramName = NestedMI->params()[p]->getName().str();
    result[paramName] = resolveTokenSeq(rawArgs[p], bindings);
  }

  return result;
}

// Variant of extractAndBind that operates on a flat token sequence instead of a
// body token array — used when an argument value is itself a macro call
static ArgBindings extractAndBindFromSeq(const MacroInfo *NestedMI,
                                         const std::vector<Token> &Toks,
                                         const ArgBindings &bindings) {
  if (!NestedMI) {
    return {};
  }

  if (Toks.size() < 2) {
    return {};
  }

  if (Toks[1].isNot(tok::l_paren)) {
    return {};
  }
  int dummy = 0;
  return extractAndBind(NestedMI, Toks, 0, bindings, dummy);
}

// Checks if token T is an object-like macro; if so, emits its expansion tokens
// into result and records the body line
static bool tryEmitObjectMacro(MacroExpansionMap &macroExpansionLines,
                               const Token &T, unsigned bodyLine,
                               const std::string &macroName, unsigned callLine,
                               Preprocessor &PP, const SourceManager &SM,
                               ArgRealLineInfo &result) {
  if (!T.is(tok::identifier)) {
    return false;
  }

  IdentifierInfo *TokII = T.getIdentifierInfo();
  if (!TokII) {
    return false;
  }

  MacroDefinition MD = PP.getMacroDefinition(TokII);
  if (!MD) {
    return false;
  }

  MacroInfo *ObjMI = MD.getMacroInfo();
  if (!ObjMI || ObjMI->isFunctionLike()) {
    return false;
  }

  auto &vec = macroExpansionLines[TokII->getName().str()].extraCalls;
  for (const Token &Bt : ObjMI->tokens()) {
    result.emplace_back(bodyLine, macroName, callLine,
                        Lexer::getSpelling(Bt, SM, PP.getLangOpts()));
  }

  vec.push_back(MacroCallLine{bodyLine, true});
  return true;
}

// Emits each token of an argument's value directly into result, delegating to
// tryEmitObjectMacro for any object-like macro tokens encountered (emit direct
// use tokens (Case 1C))
static void emitDirectUse(MacroExpansionMap &macroExpansionLines,
                          unsigned bodyLine, const std::string &macroName,
                          unsigned callLine, const std::vector<Token> &ArgToks,
                          Preprocessor &PP, const SourceManager &SM,
                          ArgRealLineInfo &result) {
  for (const Token &T : ArgToks) {
    if (tryEmitObjectMacro(macroExpansionLines, T, bodyLine, macroName,
                           callLine, PP, SM, result)) {
      continue;
    }

    std::string text = Lexer::getSpelling(T, SM, PP.getLangOpts());
    result.emplace_back(bodyLine, macroName, callLine, text);
  }
}

// Returns true if isMacroArg is already set, or if any binding's token sequence
// is itself a macro call.
static bool checkAnyArgIsMacro(bool isMacroArg,
                               const ArgBindings &nestedBindings,
                               Preprocessor &PP) {
  if (isMacroArg)
    return true;
  for (auto &kv : nestedBindings) {
    if (isMacroCall(kv.second, PP))
      return true;
  }
  return false;
}

// Handles Case 1A: the argument is a bare macro name and the call `name(...)`
// appears in the body; extracts nested bindings and recurses into
// collectMacroArgSourceInfo ((bare macro x(...)))
static bool tryHandleBareMacro(MacroExpansionMap &macroExpansionLines,
                               const std::vector<Token> &ArgToks,
                               const ArrayRef<Token> BodyToks, int i,
                               unsigned bodyLine, ArgBindings &bindings,
                               bool isMacroArg, Preprocessor &PP,
                               const SourceManager &SM, ArgRealLineInfo &result,
                               int &endIdx) {

  if (!ArgToks[0].is(tok::identifier)) {
    return false;
  }

  IdentifierInfo *ArgII = ArgToks[0].getIdentifierInfo();
  if (!ArgII) {
    return false;
  }

  MacroInfo *BareMI = PP.getMacroDefinition(ArgII).getMacroInfo();
  if (!BareMI || !BareMI->isFunctionLike()) {
    return false;
  }

  endIdx = i;
  ArgBindings nestedBindings =
      extractAndBind(BareMI, BodyToks, i, bindings, endIdx);

  bool anyArgIsMacro = checkAnyArgIsMacro(isMacroArg, nestedBindings, PP);

  auto &vec = macroExpansionLines[ArgII->getName().str()].extraCalls;
  vec.push_back(MacroCallLine{bodyLine, anyArgIsMacro});

  collectMacroArgSourceInfo(macroExpansionLines, BareMI, ArgII->getName().str(),
                            nestedBindings, bodyLine, PP, SM, result,
                            anyArgIsMacro);
  return true;
}

// Handles Case 1B: the argument is a complete macro call expression; extracts
// its bindings and recurses into collectMacroArgSourceInfo marked as a
// macro-arg context (param is macro call ())
static void handleParamMacroCall(MacroExpansionMap &macroExpansionLines,
                                 MacroInfo *ArgMI,
                                 const std::vector<Token> &ArgToks,
                                 unsigned bodyLine, ArgBindings &bindings,
                                 Preprocessor &PP, const SourceManager &SM,
                                 ArgRealLineInfo &result) {

  IdentifierInfo *ArgII = ArgToks[0].getIdentifierInfo();
  if (!ArgII) {
    return;
  }

  ArgBindings nestedBindings = extractAndBindFromSeq(ArgMI, ArgToks, bindings);

  auto &vec = macroExpansionLines[ArgII->getName().str()].extraCalls;
  if (bodyLine != 0) {
    vec.push_back(MacroCallLine{bodyLine, true});
  }

  collectMacroArgSourceInfo(macroExpansionLines, ArgMI, ArgII->getName().str(),
                            nestedBindings, bodyLine, PP, SM, result, true);
}

// Handles Case 2: a function-like macro appearing directly in the body (not via
// a parameter); extracts call-site bindings
//  and recurses into collectMacroArgSourceInfo (nested macro in body)
static void handleNestedMacro(MacroExpansionMap &macroExpansionLines,
                              MacroInfo *NestedMI, IdentifierInfo *II,
                              unsigned nestedCallLine,
                              const ArrayRef<Token> BodyToks, int i,
                              ArgBindings &bindings, bool isMacroArg,
                              Preprocessor &PP, const SourceManager &SM,
                              ArgRealLineInfo &result, int &endIdx) {
  endIdx = i;
  ArgBindings nestedBindings =
      extractAndBind(NestedMI, BodyToks, i, bindings, endIdx);

  bool anyArgIsMacro = checkAnyArgIsMacro(isMacroArg, nestedBindings, PP);

  auto &vec = macroExpansionLines[II->getName().str()].extraCalls;
  if (nestedCallLine != 0) {
    vec.push_back(MacroCallLine{nestedCallLine, anyArgIsMacro});
  }

  collectMacroArgSourceInfo(macroExpansionLines, NestedMI, II->getName().str(),
                            nestedBindings, nestedCallLine, PP, SM, result,
                            anyArgIsMacro);
}

// Returns true for tokens that should be skipped during body analysis:
// stringification operands, token-paste operands, non-identifiers, and invalid
// identifiers
static bool shouldSkipToken(const Token &Tok,
                            const std::vector<Token> &BodyToks, int i) {
  // Skip stringification: '#param' → parameter is not treated as normal token
  if (i > 0 && BodyToks[i - 1].is(tok::hash))
    return true;

  // Skip token pasting on left side: 'param ## x'
  if (i + 1 < (int)BodyToks.size() && BodyToks[i + 1].is(tok::hashhash))
    return true;

  // Skip token pasting on right side: 'param ## x'
  if (i > 0 && BodyToks[i - 1].is(tok::hashhash))
    return true;

  // Skip non-identifiers and invalid identifiers
  if (Tok.isNot(tok::identifier) || !Tok.getIdentifierInfo())
    return true;

  return false;
}

// Builds an ArgBindings map from the preprocessor-produced MacroArgs* at a
// top-level call site, mapping each parameter name to its raw token sequence.
ArgBindings collectMacroArgs(const MacroInfo *MI, const MacroArgs *Args,
                             Preprocessor &PP, SourceManager &SM) {
  ArgBindings bindings;
  if (!Args) {
    return bindings;
  }

  unsigned numParams = MI->getNumParams();
  for (unsigned p = 0; p < numParams; p++) {
    std::string paramName = MI->params()[p]->getName().str();
    const Token *ArgToks = Args->getUnexpArgument(p);
    std::vector<Token> seq;
    for (const Token *T = ArgToks; T->isNot(tok::eof); ++T) {
      seq.push_back(*T);
    }
    bindings[paramName] = seq;
  }

  return bindings;
}

// Recursively walks a macro body, classifies each identifier as a parameter or
// nested macro call, and appends (bodyLine, macroName, callLine, expandedText)
// tuples to result.
void collectMacroArgSourceInfo(MacroExpansionMap &macroExpansionLines,
                               const MacroInfo *MI,
                               const std::string &macroName,
                               ArgBindings &bindings, unsigned callLine,
                               Preprocessor &PP, const SourceManager &SM,
                               ArgRealLineInfo &result, bool isMacroArg) {
  ScopedAccumTimer _t_collect("collectMacroArgSourceInfo");
  if (!MI) {
    return;
  }

  auto bodyToks = MI->tokens();
  int i = 0;

  while (i < (int)bodyToks.size()) {
    const Token &Tok = bodyToks[i];

    if (shouldSkipToken(Tok, bodyToks, i)) {
      i++;
      continue;
    }

    IdentifierInfo *II = Tok.getIdentifierInfo();
    int paramIdx = MI->getParameterNum(II);

    // CASE 1: PARAM , current token is parameter
    if (paramIdx >= 0) {
      std::string paramName = II->getName().str();
      unsigned bodyLine = SM.getSpellingLineNumber(Tok.getLocation());

      auto it = bindings.find(paramName); // find corresponding expanded tokens
      std::vector<Token> ArgToks =
          (it != bindings.end()) ? it->second : std::vector<Token>{};

      MacroInfo *ArgMI = isMacroCall(
          ArgToks, PP); // check if parameter is macro call in argument()

      bool nextIsParen =
          (i + 1 < (int)bodyToks.size() && bodyToks[i + 1].is(tok::l_paren));

      // Case 1A: bare macro x(...), in argument is given macro name, the call
      // is inside body
      if (!ArgMI && nextIsParen) {
        int endIdx = i;
        if (tryHandleBareMacro(macroExpansionLines, ArgToks, bodyToks, i,
                               bodyLine, bindings, isMacroArg, PP, SM, result,
                               endIdx)) {
          i = endIdx;
          continue;
        }
      }

      // Case 1B: param is macro call, in argument is given macro call()
      if (ArgMI && !ArgToks.empty()) {
        handleParamMacroCall(macroExpansionLines, ArgMI, ArgToks, bodyLine,
                             bindings, PP, SM, result);
      }
      // Case 1C: direct plain use of parameter, note it also coud be macro call
      // without args which is handeled inside this function
      else if (!nextIsParen) {
        emitDirectUse(macroExpansionLines, bodyLine, macroName, callLine,
                      ArgToks, PP, SM, result);
      }
    } else {
      // CASE 2: nested macro in body
      MacroDefinition D = PP.getMacroDefinition(II);
      MacroInfo *NestedMI = D.getMacroInfo();
      if (NestedMI && NestedMI->isFunctionLike()) {
        unsigned nestedCallLine = SM.getSpellingLineNumber(Tok.getLocation());
        int endIdx = i;

        handleNestedMacro(macroExpansionLines, NestedMI, II, nestedCallLine,
                          bodyToks, i, bindings, isMacroArg, PP, SM, result,
                          endIdx);
        i = endIdx;
        continue;
      }
    }

    i++;
  }
}
