#include "preprocessorChanger.h"
#include "macroArgAnalysis.h"

#include "clang/Basic/DiagnosticOptions.h"
#include "clang/Basic/FileManager.h"
#include "clang/Basic/SourceManager.h"
#include "clang/Basic/TargetInfo.h"
#include "clang/Basic/TargetOptions.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Frontend/CompilerInvocation.h"
#include "clang/Frontend/TextDiagnosticPrinter.h"
#include "clang/Lex/MacroArgs.h"
#include "clang/Lex/Preprocessor.h"
#include "clang/Lex/Token.h"
#include "clang/Tooling/CommonOptionsParser.h"
#include "clang/Tooling/Tooling.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Host.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/raw_ostream.h"

#include "clang/Tooling/CompilationDatabase.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/Allocator.h"
#include "llvm/Support/StringSaver.h"

#include "../plugin_helpers/extra_flags_helper.h"
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stack>

// ---------------------------------------------------------------------------
// Profiling helpers
// ---------------------------------------------------------------------------

std::unordered_map<std::string, std::chrono::nanoseconds> AccumTimers::totals;
std::mutex AccumTimers::mu;

void print_accum_timers_if_requested() {
  const char *env = std::getenv("PREPROC_PROFILE_LOG");
  if (!env)
    return;

  const bool to_stdout =
      std::strncmp(env, "1", 2) == 0 || std::strncmp(env, "true", 5) == 0;

  std::ostream &out = to_stdout ? std::cout : std::cerr;
  out << "\n[preprocessor timings]" << std::endl;
  std::lock_guard<std::mutex> lk(AccumTimers::mu);
  for (auto &kv : AccumTimers::totals) {
    double ms = kv.second.count() / 1e6;
    out << kv.first << ": " << ms << " ms" << std::endl;
  }
}

void PreprocessAction::refreshCallbackSnapshots(
    MacroCallbacks &CB, MacroArgSourceInfo &outArgsRealLines,
    SourceLocation &Loc, PresumedLoc &CallSiteLoc, SourceLocation &ExpansionLoc,
    std::string &macroNameStr) {
  ScopedAccumTimer _t_getMacroExp("AddNewLine:CB_getMacroExpansionLines");
  macroExpansionLines = CB.getMacroExpansionLines();

  ScopedAccumTimer _t_getHasEmpty("AddNewLine:CB_getHasEmptyLine");
  hasEmptyLine = CB.getHasEmptyLine();

  ScopedAccumTimer _t_getMacroDefStarts("AddNewLine:CB_getMacroDefStarts");
  macroDefstarts = CB.getMacroDefStarts();

  // Re-obtain argsRealLines only for macro expansion tokens; this copy is still
  // needed when rewriting argument-origin metadata for macro-arg expansions.
  outArgsRealLines = CB.getArgsRealLines();

  ExpansionLoc = SM->getExpansionLoc(Loc);
  CallSiteLoc = SM->getPresumedLoc(ExpansionLoc);
  macroNameStr = PP->getImmediateMacroName(Loc).str();

  ScopedAccumTimer _t_setReal("AddNewLine:setRealMacroLocAndName");
  setRealMacroLocAndName(Loc, macroNameStr);
}

void PreprocessAction::accessMacroDataForMacro(
    const std::string &macroNameStr, unsigned &currMacroCallLine,
    std::vector<unsigned> &nestedChain, std::string &expandedFilename) {
  ScopedAccumTimer _t_accessMacroData("AddNewLine:accessMacroExpansionData");
  auto &nestedChainExpansionFile = macroExpansionLines[macroNameStr];
  currMacroCallLine = nestedChainExpansionFile.callLine;
  nestedChain = nestedChainExpansionFile.parentChain;
  expandedFilename = nestedChainExpansionFile.callFile;
}

void PreprocessAction::computeMacroContext(const SourceLocation &Loc,
                                           SourceLocation &DefLoc,
                                           PresumedLoc &MacroDefLoc,
                                           std::string &macroDefintionFileName,
                                           unsigned &currMacroLine,
                                           unsigned &maxLine) {
  DefLoc = SM->getSpellingLoc(Loc); // Where the macro text comes from
  MacroDefLoc = SM->getPresumedLoc(DefLoc);
  macroDefintionFileName = getFileNameOfMacroDefintion(MacroDefLoc);
  currMacroLine = SM->getSpellingLineNumber(Loc);

  if (!SM->isInSystemHeader(DefLoc)) {
    ScopedAccumTimer _t_getMaxLine("AddNewLine:getMaxLineNumberForFile");
    maxLine = getMaxLineNumberForFile(MacroDefLoc);
  } else {
    maxLine = 0;
  }
}

void PreprocessAction::handleMacroArgExpansion(
    const SourceLocation &Loc, unsigned &currMacroLine,
    MacroArgSourceInfo &argsRealLines, std::string &macroNameStr,
    StringRef TokenText, MacroCallbacks &CB) {
  if (SM->isMacroArgExpansion(Loc)) {
    ScopedAccumTimer _t_setArg("AddNewLine:_setCorrectMacroArgLine");
    _setCorrectMacroArgLine(currMacroLine, argsRealLines, macroNameStr,
                            TokenText);
    CB.setArgsRealLines(argsRealLines);
  }
}

// ---------------------------------------------------------------------------
// Command line options
// ---------------------------------------------------------------------------

static cl::OptionCategory ToolCategory("Macro Expander");

static cl::opt<std::string> OutputFilename("o", cl::desc("Output file"),
                                           cl::value_desc("filename"),
                                           cl::init("-"),
                                           cl::cat(ToolCategory));

cl::opt<std::string>
    ExtraFlags("flags", cl::desc("Extra compilation flags as one string"),
               cl::value_desc("flags"), cl::cat(ToolCategory));

MacroCallbacks::MacroCallbacks(Preprocessor &PP)
    : PP(PP), SM(PP.getSourceManager()) {}

void MacroCallbacks::MacroDefined(const Token &MacroNameTok,
                                  const MacroDirective *MD) {

  const MacroInfo *MI = MD->getMacroInfo();
  if (!MI) {
    return;
  }

  if (MI->tokens_empty())
    return;

  SourceLocation NameEnd = MacroNameTok.getEndLoc();
  SourceLocation FirstTok = MI->getReplacementToken(0).getLocation();

  CharSourceRange Range = CharSourceRange::getCharRange(NameEnd, FirstTok);

  StringRef text = Lexer::getSourceText(Range, SM, PP.getLangOpts());

  SourceLocation Start = MI->getDefinitionLoc();
  unsigned baseLine = SM.getSpellingLineNumber(Start);
  macroDefstarts[MacroNameTok.getIdentifierInfo()->getName().str()] = baseLine;

  if (text.contains("\\")) {
    hasEmptyLine[MacroNameTok.getIdentifierInfo()->getName().str()] = baseLine;
  }
}

void MacroCallbacks::updateExpansionMap(const PresumedLoc &PLoc,
                                        bool isNotSystemHeader,
                                        const SourceRange &Range,
                                        const std::string &macroName,
                                        const FullSourceLoc &FullStart,
                                        const PresumedLoc &MacroCallLoc) {
  if (PLoc.isValid() && isNotSystemHeader) {
    auto &exp = macroExpansionLines[macroName];
    exp.callLine = FullStart.getSpellingLineNumber(); // call line
    std::vector<MacroCallLine> &macroNameAsArgAdditionalLines = exp.extraCalls;
    if (!macroNameAsArgAdditionalLines.empty()) {
      auto firstCallLineIt = macroNameAsArgAdditionalLines.begin();
      exp.callLine = firstCallLineIt->line;
      // Remove if already used, if its isCallFromArg is false which means it
      // must be saved for addition when multiple times call of macro which is
      // called in outer macro
      if (!firstCallLineIt->isCallFromArg) {
        macroNameAsArgAdditionalLines.erase(firstCallLineIt);
      }
    }

    // collecting parents macros
    std::vector<std::string> parentStack = collectParentMacros(Range);
    exp.parentChain.clear();
    if (!parentStack.empty()) {
      for (size_t i = 0; i < parentStack.size(); ++i) {
        exp.parentChain.push_back(macroExpansionLines[parentStack[i]].callLine);
      }
    }
    exp.callFile = MacroCallLoc.getFilename(); // call file
    expansionStack.emplace_back(macroName, Range);
  }
}

void MacroCallbacks::processFunctionLikeExpansion(const MacroInfo *MI,
                                                  const MacroArgs *Args,
                                                  const SourceLocation &Loc,
                                                  const std::string &macroName,
                                                  const SourceRange &Range) {
  if (!MI)
    return;

  if (!MI->isFunctionLike() || !Args) {
    return; // no arguments
  }

  // We need to analyze only the outermost macros, since our
  // collectMacroArgSourceInfo function is recursive, so if current macro's
  // location falls inside the outermost range → skip
  if (isInOutermost &&
      SM.isBeforeInTranslationUnit(outermostRange.getBegin(), Loc) &&
      SM.isBeforeInTranslationUnit(Loc, outermostRange.getEnd()))
    return;

  // This is an outermost expansion
  outermostRange = Range;
  isInOutermost = true;
  ArgBindings bindings = collectMacroArgs(MI, Args, PP, SM);
  ArgRealLineInfo tuples;
  unsigned callLine = macroExpansionLines[macroName].callLine;

  collectMacroArgSourceInfo(macroExpansionLines, MI, macroName, bindings,
                            callLine, PP, SM, tuples, false);
  MacroArgSourceInfo macroArgSourceInfo(tuples);
  argsRealLines = macroArgSourceInfo;
}

void MacroCallbacks::MacroExpands(const Token &MacroNameTok,
                                  const MacroDefinition &MD, SourceRange Range,
                                  const MacroArgs *Args) {
  const MacroInfo *MI = MD.getMacroInfo();
  SourceManager &SM = PP.getSourceManager();
  SourceLocation Loc =
      MacroNameTok.getLocation(); // location where macro name was expanded
  PresumedLoc PLoc = SM.getPresumedLoc(Loc);
  bool isNotSystemHeader = !SM.isInSystemHeader(Loc);

  /* location where macro name token was written (as it is function MacroExpands
  it means macro name location in call line) */
  SourceLocation CallLoc = SM.getSpellingLoc(Loc);
  /* getPresumedLoc converts a SourceLocation to a human-readable location:
  Provides the filename, line number, and column number.*/
  PresumedLoc MacroCallLoc = SM.getPresumedLoc(CallLoc);
  std::string macroName = PP.getSpelling(MacroNameTok);

  // when as arg we have macro call with arg as here macro3: macro1(66,
  // macro3(66)); here macroExpands is called one time but call of second arg
  // coud be multiple times so bool is preserved which 1 signs the multiple
  // places where it is called

  /* FullStart allows advanced queries, like: FullStart.isMacroID() → check if
  it’s from a macro expansion, FullStart.getExpansionLoc() → get where it
  expands, FullStart.getFileID() → get internal file ID */
  FullSourceLoc FullStart(Range.getBegin(), SM);

  // Update expansion map and stack when the expansion location is valid.
  updateExpansionMap(PLoc, isNotSystemHeader, Range, macroName, FullStart,
                     MacroCallLoc);

  // Delegate processing of function-like macros (argument collection, outermost
  // handling)
  processFunctionLikeExpansion(MI, Args, Loc, macroName, Range);
}

std::vector<std::string>
MacroCallbacks::collectParentMacros(const SourceRange &Range) {
  std::vector<std::string> parentLines;
  parentLines.reserve(expansionStack.size());
  auto it = expansionStack.rbegin();
  while (it != expansionStack.rend()) {
    const SourceRange &Pr = it->range;

    bool beginsBefore =
        SM.isBeforeInTranslationUnit(Pr.getBegin(), Range.getBegin());
    bool endsAfter = SM.isBeforeInTranslationUnit(Range.getEnd(), Pr.getEnd());

    if (beginsBefore && endsAfter) {
      parentLines.push_back(it->name);
      ++it;
    } else {
      auto next = expansionStack.erase(std::prev(it.base()));
      it = std::make_reverse_iterator(next);
    }
  }

  return parentLines;
}

void PreprocessAction::ExecuteAction() {
  ScopedAccumTimer _t_exec("ExecuteAction");
  CompilerInstance &CI = getCompilerInstance();
  PP = &CI.getPreprocessor();
  SM = &CI.getSourceManager();

  PP->SetCommentRetentionState(true, true);

  auto Callbacks = std::make_unique<MacroCallbacks>(*PP);
  MacroCallbacks *CB = Callbacks.get();

  PP->addPPCallbacks(std::move(Callbacks));
  PP->EnterMainSourceFile();
  PrintPreprocessedTokens(*CB);
}

void PreprocessAction::PrintPreprocessedTokens(MacroCallbacks &CB) {
  ScopedAccumTimer _t_print("PrintPreprocessedTokens");
  Token Tok;
  SourceLocation prevLoc;
  bool first = true;

  bool insideMacroExpansion = false;
  bool prevTokTextHasNewLine = false;
  unsigned prevMacroLine = 0;
  unsigned prevMaxLine = 0;
  unsigned sameMacroCallLine = 0;
  bool lastMacroLine = false;

  while (true) {
    PP->Lex(Tok);
    if (Tok.is(tok::eof))
      break;

    SourceLocation Loc = Tok.getLocation();
    StringRef Spelling = PP->getSpelling(Tok);

    StringRef TokenText = getTokenText(Loc);

    bool isMacroNotSystemHeader = Tok.getLocation().isMacroID() &&
                                  !SM->isInSystemHeader(Tok.getLocation());

    if (!isMacroNotSystemHeader && Tok.is(tok::comment)) {
      continue;
    }

    if (!first) {
      // Check if the current token location and previous token location are on
      // the same source line
      bool sameLine = SM->getPresumedLoc(Loc).getLine() ==
                      SM->getPresumedLoc(prevLoc).getLine();
      if (!isMacroNotSystemHeader) {
        // If not a macro token (or is in a system header), insert space or
        // newline based on line continuity
        OS << (sameLine ? " " : "\n");
      } else {
        if (sameLine)
          OS << " ";
      }
    }

    AddNewLineMacroExpandLineComment(
        Tok, insideMacroExpansion, prevMacroLine, sameMacroCallLine,
        lastMacroLine, TokenText, prevTokTextHasNewLine, prevMaxLine, CB);

    if (!isMacroNotSystemHeader) {
      OS << TokenText;
    }

    first = false;
    prevLoc = Loc;
    prevTokTextHasNewLine = containsNewline(TokenText);
  }

  OS << "\n";
}

void PreprocessAction::AddNewLineMacroExpandLineComment(
    Token &Tok, bool &insideMacroExpansion, unsigned &sameMacroCallLine,
    unsigned &prevMacroLine, bool &lastMacroLine, StringRef TokenText,
    bool prevTokTextHasNewLine, unsigned &prevMaxLine, MacroCallbacks &CB) {

  ScopedAccumTimer _t_addcomment("AddNewLineMacroExpandLineComment");

  SourceLocation Loc = Tok.getLocation();
  unsigned maxLine = 0;
  bool isMacroNotSystemHeader = Loc.isMacroID() && !SM->isInSystemHeader(Loc);

  if (isMacroNotSystemHeader) {
    MacroArgSourceInfo argsRealLines;
    SourceLocation ExpansionLoc;
    PresumedLoc CallSiteLoc;
    std::string macroNameStr;
    refreshCallbackSnapshots(CB, argsRealLines, Loc, CallSiteLoc, ExpansionLoc,
                             macroNameStr);

    SourceLocation DefLoc;
    PresumedLoc MacroDefLoc;
    std::string macroDefintionFileName;
    unsigned currMacroLine = 0;

    computeMacroContext(Loc, DefLoc, MacroDefLoc, macroDefintionFileName,
                        currMacroLine, maxLine);
    handleMacroArgExpansion(Loc, currMacroLine, argsRealLines, macroNameStr,
                            TokenText, CB);

    unsigned currMacroCallLine;
    std::vector<unsigned> nestedChain;
    std::string expandedFilename;
    accessMacroDataForMacro(macroNameStr, currMacroCallLine, nestedChain,
                            expandedFilename);

    bool validContext = prevMacroLine && prevMacroLine < prevMaxLine &&
                        currMacroLine < maxLine &&
                        (prevMacroName != macroNameStr ||
                         /* to add new line when entering macro */
                         currMacroLine != prevMacroLine ||
                         /* the current token line of defintion does not equal
                            to previous so \n is needed*/
                         prevMacroName == macroNameStr &&
                             sameMacroCallLine != currMacroCallLine);
    /* when same macro is called after each other multiple times */

    if (!insideMacroExpansion || validContext) {
      ScopedAccumTimer _t_AddCommentCall("AddNewLine:AddComment");
      AddComment(Tok, insideMacroExpansion, sameMacroCallLine, currMacroLine,
                 prevMacroLine, macroNameStr, nestedChain, expandedFilename,
                 macroDefintionFileName, prevTokTextHasNewLine, CB);
    }

    prevMaxLine = maxLine;
    {
      ScopedAccumTimer _t_MacroTokenText("AddNewLine:MacroTokenTextHasNewLine");
      auto &nestedChainExpansionFile = macroExpansionLines[macroNameStr];
      MacroTokenTextHasNewLine(TokenText, nestedChainExpansionFile,
                               expandedFilename, currMacroLine,
                               macroDefintionFileName);
    }

    lastMacroLine = true;
    prevMacroLine = currMacroLine;
    prevNestedChain = nestedChain;
  } else if (insideMacroExpansion) {
    insideMacroExpansion = false;
    if (lastMacroLine) {
      ScopedAccumTimer _t_EndMacro("AddNewLine:EndMacroExpansion");
      EndMacroExpansion(prevMacroLine);
    }

    lastMacroLine = false;
  }
}

void PreprocessAction::addLineInfo(const std::vector<unsigned> &nestedChain,
                                   unsigned &sameMacroCallLine,
                                   unsigned currMacroCallLine,
                                   unsigned currMacroLine,
                                   const std::string &expandedFilename,
                                   const std::string &macroDefintionFileName,
                                   bool addSlash) {

  if (macroRedoneCallLine != 0) {
    macroDefstarts[macroRedoneMacroName] = macroRedoneCallLine;
    macroRedoneMacroName = "";
    macroRedoneCallLine = 0;
    call = 0;
    beforeCall = 0;
  }

  sameMacroCallLine = currMacroCallLine;
  OS << "\n#line " << currMacroCallLine;

  for (auto line : nestedChain) {
    OS << " " << line;
  }

  OS << " \"" << expandedFilename << "\" " << currMacroLine << " \""
     << macroDefintionFileName << "\"\n";

  if (addSlash) {
    OS << "\\";
  }
}

void PreprocessAction::setCorrectCallLineForMacroCallInArg(
    const std::string &macroNameStr, unsigned currMacroLine,
    MacroCallbacks &CB) {
  auto &defstart = macroDefstarts[macroNameStr];
  if (defstart != 0 &&
      (defstart == currMacroLine || defstart == currMacroLine - 1)) {
    // To block macroDefstarts[macroNameStr] == currMacroLine this condition to
    // be true until we go out of tokens of that line
    defstart = 0;

    macroRedoneCallLine = defstart;
    macroRedoneMacroName = macroNameStr;

    // Updating the call line of multiple macro call lines which is given () in
    // macro argument
    auto &exp = macroExpansionLines[macroNameStr];
    std::vector<MacroCallLine> &macroNameAsArgAdditionalLines = exp.extraCalls;
    if (!macroNameAsArgAdditionalLines.empty()) {
      for (auto it = macroNameAsArgAdditionalLines.begin();
           it != macroNameAsArgAdditionalLines.end(); ++it) {
        if (it->isCallFromArg) {
          beforeCall = exp.callLine;
          exp.callLine = it->line;

          call = it->line;
          macroNameAsArgAdditionalLines.erase(it);
          CB.setMacroExpansionLines(macroExpansionLines);
          break;
        }
      }
    }
  }
}

void PreprocessAction::AddComment(
    const Token &Tok, bool &insideMacroExpansion, unsigned &sameMacroCallLine,
    unsigned currMacroLine, unsigned &prevMacroLine,
    const std::string &macroNameStr, std::vector<unsigned> &nestedChain,
    const std::string &expandedFilename,
    const std::string &macroDefintionFileName, bool prevTokTextHasNewLine,
    MacroCallbacks &CB) {

  auto &exp = macroExpansionLines[macroNameStr];
  unsigned currMacroCallLine = exp.callLine;

  for (auto &nestedLine : exp.parentChain) {
    if (beforeCall != 0 && nestedLine == beforeCall) {
      nestedLine = call;
    }
  }

  nestedChain = exp.parentChain;

  // when we have macro1(66, macro3(88)); and inside macro1 second arg is called
  // multiple times its call line is remained same every time, as for this call
  // macroExpands called only one time the call line is set only one time(first
  // call line) also, so its need to be updated for call of second time, for
  // that reason when macroName is changed call line is updated
  bool needLineDirective = !prevTokTextHasNewLine;

  if (needLineDirective) {
    setCorrectCallLineForMacroCallInArg(macroNameStr, currMacroLine, CB);
  }

  currMacroCallLine = exp.callLine;

  if (!insideMacroExpansion) {
    OS << "\n#start" << currMacroCallLine;
    insideMacroExpansion = true;
  }

  // Switched to a different macro at the same nesting depth — sibling macros
  // sharing the same parent call line
  bool addSlash = false;
  if (prevMacroName != macroNameStr &&
      nestedChain.size() == prevNestedChain.size() && nestedChain.size() > 0 &&
      std::equal(nestedChain.begin(), nestedChain.end(),
                 prevNestedChain.begin())) {
    addSlash = true;
  }

  unsigned hasOnlySlashLine = hasEmptyLine[macroNameStr];
  if (hasOnlySlashLine == currMacroLine - 1 &&
      ((
           prevMacroName != macroNameStr && nestedChain.size() > prevNestedChain
                                                                     .size() /* entering a deeper nesting level than the previous token */) ||
       (prevMacroName == macroNameStr &&
        sameMacroCallLine !=
            currMacroCallLine) /* same macro called multiple times*/
       || addSlash /* sibling macro transition on the same parent call line */
       ||
       prevNestedChain.size() == 0 /* first token of the outermost macro */)) {

    addLineInfo(nestedChain, sameMacroCallLine, currMacroCallLine,
                currMacroLine - 1, expandedFilename, macroDefintionFileName,
                true);
  }

  if (needLineDirective) {
    addLineInfo(nestedChain, sameMacroCallLine, currMacroCallLine,
                currMacroLine, expandedFilename, macroDefintionFileName);
  }

  prevMacroLine = currMacroLine;
  prevMacroName = macroNameStr;
}

void PreprocessAction::MacroTokenTextHasNewLine(
    StringRef TokenText,
    const MacroExpansionInfo &currMacroCallLineAndPreviousCallLines,
    StringRef ExpandedFilename, unsigned currMacroLine,
    const std::string &definedFileName) {
  if (TokenText.contains('\n')) {
    int quotesCount = 0;
    bool addQuotesAtFront = false;
    char prev = '\0';
    bool escaped = false; // track escaped quotes

    unsigned currMacroCallLine = currMacroCallLineAndPreviousCallLines.callLine;
    std::vector<unsigned> nestedChain =
        currMacroCallLineAndPreviousCallLines.parentChain;

    for (size_t i = 0; i < TokenText.size(); ++i) {
      char c = TokenText[i];
      if (c == '"' && !escaped) {
        ++quotesCount;
      }

      if (c == '\n') {
        if (quotesCount ==
            1) { // We have new line token and also there is only one quote
                 // before new line, so we add in the end
          OS << "\"";
          addQuotesAtFront = true;
        }

        unsigned currMacroCallLine =
            currMacroCallLineAndPreviousCallLines.callLine;
        std::vector<unsigned> nestedChain =
            currMacroCallLineAndPreviousCallLines.parentChain;

        OS << "\n#line " << currMacroCallLine;
        for (int j = 0; j < nestedChain.size(); ++j) {
          OS << " " << nestedChain[j];
        }

        OS << " \"" << ExpandedFilename << "\" " << currMacroLine << " \""
           << definedFileName << "\""
           << "\n";
        escaped = false;
      } else {
        if (quotesCount == 1 && addQuotesAtFront) {
          OS << "\"";
          addQuotesAtFront = false;
        } else if (quotesCount == 2 && prev == '\n') {
          OS << "\"";
          addQuotesAtFront = false;
          quotesCount = 0;
        }

        char next = (i + 1 < TokenText.size()) ? TokenText[i + 1] : '\0';

        // To skip the last / at the end of macro line
        if (next != '\n') {
          OS << c;
        }
      }

      // correct escape tracking
      escaped = (c == '\\' && !escaped);
      prev = c;
    }
  } else {
    OS << TokenText;
  }
}

StringRef PreprocessAction::getTokenText(const SourceLocation &Loc) {
  SourceManager &SM = PP->getSourceManager();

  SourceLocation CurrentLoc = Loc;
  // Unwind macro expansions
  while (CurrentLoc.isMacroID()) {
    CurrentLoc = SM.getImmediateSpellingLoc(CurrentLoc);
  }

  // Get presumed location (filename and line info after preprocessing)
  PresumedLoc PLoc = SM.getPresumedLoc(CurrentLoc);
  unsigned lineNumber = PLoc.getLine();

  // Get end location of token
  SourceLocation EndLoc =
      Lexer::getLocForEndOfToken(CurrentLoc, 0, SM, PP->getLangOpts());

  // Extract source range
  CharSourceRange Range = CharSourceRange::getCharRange(CurrentLoc, EndLoc);

  // Extract and return the token text
  return Lexer::getSourceText(Range, SM, PP->getLangOpts());
}

void PreprocessAction::setRealMacroLocAndName(SourceLocation &Loc,
                                              std::string &macroNameStr) {
  /* If instead of the macro we get argument location, get real macro by getting
  its caller, see example from tests/macro_in_macro/project : #define
  CALL_OP(op, num) op##num() here as macro name is extracted op (which is
  argument), not CALL_OP, so by getting argument caller we'll get correct macro
  name */
  auto &exp = macroExpansionLines[macroNameStr];
  if (!exp.callLine) {
    SourceLocation caller = SM->getImmediateMacroCallerLoc(Loc);
    // Move up one expansion level
    Loc = caller;
    macroNameStr = PP->getImmediateMacroName(Loc).str();
  }

  if (!exp.callLine) {
    reportMacroNameExtractionWarning(Loc);
  }
}

unsigned
PreprocessAction::_getArgLine(const MacroArgSourceInfo &argsRealLines) {
  if (!argsRealLines.lines.empty()) {
    return argsRealLines.lines.front().realUseLine;
  }
  return 0; // sentinel value when empty
}

void PreprocessAction::_removeUsedLine(MacroArgSourceInfo &argsRealLines) {
  if (argsRealLines.lines.size() == 1) {
    argsRealLines.lines.pop_back();
  } else if (!argsRealLines.lines.empty()) {
    argsRealLines.lines.erase(argsRealLines.lines.begin());
  }
}

void PreprocessAction::_setCorrectMacroArgLine(
    unsigned &currMacroLine, MacroArgSourceInfo &argsRealLines,
    std::string &macroNameStr, StringRef TokenText) {
  if (argsRealLines.lines.empty())
    return;

  // is_inside_macro_call_arg shows are the first elems of  line real argument
  // lines the argument lines of macro which is called in outer macro argument
  std::string macroArgExpandedToken = argsRealLines.lines.front().expandedToken;

  if (macroArgExpandedToken != TokenText) {
    return;
  }

  currMacroLine = _getArgLine(argsRealLines);
  if (!argsRealLines.lines.empty()) {
    macroNameStr = argsRealLines.lines.front().macroName;
  }
  _removeUsedLine(argsRealLines);
}

unsigned
PreprocessAction::getMaxLineNumberForFile(const PresumedLoc &MacroDefLoc) {
  // Count number of newlines to determine the max line number
  unsigned LineCount = 0;
  const FileEntry *FE = getFileEntryFromPresumedLoc(MacroDefLoc);

  if (!FE) {
    reportFileNotFoundWarning(MacroDefLoc);
    return 0;
  }

  FileID FID = SM->translateFile(FE);
  if (!FID.isValid()) {
    reportFileNotFoundWarning(MacroDefLoc);
    return 0;
  }

  // getBufferData to get the source text for the file
  StringRef Buffer = SM->getBufferData(FID);

  for (char C : Buffer) {
    if (C == '\n')
      ++LineCount;
  }

  // If the file is not empty but does not end with a newline, add 1
  if (!Buffer.empty() && Buffer.back() != '\n')
    ++LineCount;

  return LineCount;
}

void PreprocessAction::reportFileNotFoundWarning(const PresumedLoc &PLoc) {
  DiagnosticsEngine &DE = SM->getDiagnostics();

  unsigned ID =
      DE.getCustomDiagID(DiagnosticsEngine::Warning, "File '%0' not found");
  DE.Report(ID) << PLoc.getFilename();
}

void PreprocessAction::reportMacroNameExtractionWarning(
    const SourceLocation &Loc) {
  DiagnosticsEngine &DE = PP->getDiagnostics();
  unsigned ID =
      DE.getCustomDiagID(DiagnosticsEngine::Warning,
                         "Warning: THE macro name is extracted incorrectly.");
  DE.Report(Loc, ID);
}

const FileEntry *
PreprocessAction::getFileEntryFromPresumedLoc(const PresumedLoc &PLoc) {
  if (!PLoc.isValid())
    return nullptr;

  auto FEOrErr = SM->getFileManager().getFile(PLoc.getFilename());
  if (!FEOrErr)
    return nullptr;

  return *FEOrErr;
}

std::string
PreprocessAction::getFileNameOfMacroDefintion(const PresumedLoc &MacroDefLoc) {
  // Adding file of macro definition in preprocssed output
  const FileEntry *FE = getFileEntryFromPresumedLoc(MacroDefLoc);
  if (!FE) {
    reportFileNotFoundWarning(MacroDefLoc);
    return "";
  }

  return FE->getName().str();
}

void PreprocessAction::EndMacroExpansion(unsigned &prevMacroLine) {
  OS << "\n#end\n";
  macroExpansionLines.clear();
  prevMacroLine = 0;
}

bool PreprocessAction::containsNewline(StringRef TokenText) {
  return TokenText.contains('\n');
}

int main(int argc, const char **argv) {
  // Accumulate timing for the top-level Tool.run
  ScopedAccumTimer _t_main("Tool_run");
  // Initializes LLVM's global state
  InitLLVM X(argc, argv);
  // Parse command-line options using LLVM's CommonOptionsParser
  auto ExpectedParser = CommonOptionsParser::create(argc, argv, ToolCategory);
  if (!ExpectedParser) {
    // Print the diagnostic if option parsing fails
    errs() << ExpectedParser.takeError();
    return 1;
  }

  // Retrieve the successfully created options parser
  CommonOptionsParser &OptionsParser = ExpectedParser.get();

  // Raw pointer to the output stream used by the tool
  raw_ostream *Out = nullptr;
  // Owns the file output stream when writing to a file.
  std::unique_ptr<raw_fd_ostream> FileOut;

  // If "-" is specified, write to standard output.
  if (OutputFilename == "-") {
    Out = &outs();
  } else {
    // Otherwise, open the output file
    std::error_code EC;
    FileOut =
        std::make_unique<raw_fd_ostream>(OutputFilename, EC, sys::fs::OF_Text);

    // Handle file opening errors explicitly
    if (EC) {
      errs() << "Cannot open output file: " << EC.message() << "\n";
      return 1;
    }
    Out = FileOut.get();
  }

  // Create a ClangTool instance using compilation database and the list of
  // source files provided via the command line
  ClangTool Tool(OptionsParser.getCompilations(),
                 OptionsParser.getSourcePathList());

  appendExtraFlags(Tool, ExtraFlags);

  // Create the frontend action factory, the factory uses the output stream to
  // emit results
  ActionFactory Factory(*Out);

  // Run the Clang tool with the provided frontend action
  int rc = Tool.run(&Factory);
  // Print accumulated timers if requested via PREPROC_PROFILE_LOG
  print_accum_timers_if_requested();
  return rc;
}
