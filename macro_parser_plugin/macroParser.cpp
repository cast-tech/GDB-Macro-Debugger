#include "macroParser.h"

#include "clang/Basic/LangOptions.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Frontend/FrontendActions.h"
#include "clang/Lex/PreprocessorOptions.h"
#include "clang/Tooling/CommonOptionsParser.h"
#include "clang/Tooling/CompilationDatabase.h"
#include "clang/Tooling/Tooling.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/Allocator.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/StringSaver.h"
#include "llvm/Support/raw_ostream.h"

#include "../plugin_helpers/extra_flags_helper.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>

cl::opt<std::string>
    ExtraFlags("flags", cl::desc("Extra compilation flags as one string"),
               cl::value_desc("flags"));

// MacroInfoSaver

void MacroInfoSaver::addMacroDefinition(const std::string &macroName,
                                        const std::string &filePath,
                                        unsigned startLine, unsigned endLine) {
  macros.insert(
      {macroName,
       MacroInfos{macroName, macroName, filePath, startLine, endLine, {}}});
}

void MacroInfoSaver::addMacroExpansion(const std::string &macroName,
                                       const MacroOneExpansionInfo &expansion,
                                       const std::string &outermostCaller,
                                       const std::string &parentCaller) {
  auto foundCurrExpandedMacroNameKey =
      std::find_if(macros.begin(), macros.end(), [&](const auto &pair) {
        return pair.first == macroName &&
               pair.second.parentMacroName == macroName &&
               pair.second.outermostMacroName == macroName;
      });

  outermostCallerName = outermostCaller;
  parentCallerName = parentCaller;

  if (foundCurrExpandedMacroNameKey != macros.end()) {
    insertExpansion(foundCurrExpandedMacroNameKey, macroName, expansion);
  }
}

json MacroInfoSaver::buildExpansionJson(
    const std::vector<MacroOneExpansionInfo> &expansions) const {
  json expansionsJson = nlohmann::json::array();

  for (const auto &exp : expansions) {
    json expansionJson = {
        {MacroExpansionInfoFields::file, exp.filePath},
        {MacroExpansionInfoFields::line, exp.expansionLine},
        {MacroExpansionInfoFields::argumentMapping, exp.argumentsMap},
    };

    expansionsJson.push_back(expansionJson);
  }

  return expansionsJson;
}

json MacroInfoSaver::buildNestedMacrosJson(const std::string &macroName,
                                           const MacroInfos &data) const {
  json nestedArray = json::array();

  for (const auto &[innerName, innerData] : macros) {
    for (const auto &innerExp : innerData.expansions) {
      if (macroName == innerName) {
        continue;
      }

      bool added = false;
      if (checkExpInDefinitionRange(macroName, data, innerName, innerData,
                                    innerExp, nestedArray)) {
        added = true;
      } else if (checkInExpansionLines(macroName, data, innerName, innerData,
                                       innerExp, nestedArray)) {
        added = true;
      }

      if (added) {
        break;
      }
    }
  }

  return nestedArray;
}

json MacroInfoSaver::buildMacroJson(const std::string &macroName,
                                    const MacroInfos &data) const {
  json macroJson;
  macroJson[MacroInfoFields::name] = macroName;
  macroJson[MacroInfoFields::outerMacro] = data.outermostMacroName;
  macroJson[MacroInfoFields::parent] = data.parentMacroName;
  macroJson[MacroInfoFields::file] = data.filePath;
  macroJson[MacroInfoFields::definitionStartLine] = data.defStartLine;
  macroJson[MacroInfoFields::definitionEndLine] = data.defEndLine;
  macroJson[MacroInfoFields::expansionLines] =
      buildExpansionJson(data.expansions);
  ;

  json nestedArray = buildNestedMacrosJson(macroName, data);
  if (!nestedArray.empty()) {
    macroJson[MacroInfoFields::nestedMacros] = nestedArray;
  }

  return macroJson;
}

void MacroInfoSaver::writeToJson(const std::string &file) {
  try {
    deleteMacrosWithZeroExpansionLines();
    nlohmann::json j = buildJson();

    std::ofstream outFile(file);
    if (!outFile) {
      errs() << "Failed to open file for writing!\n";
      return;
    }

    outFile << j.dump(2);

    if (outFile.fail()) {
      errs() << "Failed to write to file!\n";
    }
  } catch (std::exception &ex) {
    errs() << ex.what() << '\n';
    errs() << "Failed to write json to file!\n";
  }
}

void MacroInfoSaver::insertExpansion(
    MacroMultimap::iterator foundCurrExpandedMacroNameKey,
    const std::string &macroName, const MacroOneExpansionInfo &expansion) {
  for (auto &[currMacroName, macroInfo] : macros) {
    if (currMacroName == macroName &&
        macroInfo.parentMacroName == parentCallerName &&
        macroInfo.outermostMacroName == outermostCallerName) {
      macroInfo.expansions.push_back(expansion);
      return;
    }
  }

  auto newItWithSameMacroName = macros.insert(*foundCurrExpandedMacroNameKey);
  newItWithSameMacroName->second.parentMacroName = parentCallerName;
  newItWithSameMacroName->second.outermostMacroName = outermostCallerName;
  newItWithSameMacroName->second.expansions.clear();
  newItWithSameMacroName->second.expansions.push_back(expansion);
}

bool MacroInfoSaver::checkExpInDefinitionRange(
    const std::string &macroName, const MacroInfos &data,
    const std::string &innerName, const MacroInfos &innerData,
    const MacroOneExpansionInfo &innerExp, json &nestedArray) const {
  if (innerExp.expansionLine >= data.defStartLine &&
      innerExp.expansionLine <= data.defEndLine) {
    if (macroName == innerData.parentMacroName &&
        data.outermostMacroName == innerData.outermostMacroName) {
      nestedArray.push_back(buildMacroJson(innerName, innerData));
      return true;
    }
  }
  return false;
}

// The case when the argument is macro call
bool MacroInfoSaver::checkInExpansionLines(
    const std::string &macroName, const MacroInfos &data,
    const std::string &innerName, const MacroInfos &innerData,
    const MacroOneExpansionInfo &innerExp, json &nestedArray) const {
  for (const auto &expLine : data.expansions) {
    if (innerExp.expansionLine == expLine.expansionLine &&
        innerExp.filePath == expLine.filePath) {
      if (macroName == innerData.parentMacroName &&
          data.outermostMacroName == innerData.outermostMacroName) {
        nestedArray.push_back(buildMacroJson(innerName, innerData));
        return true;
      }
    }
  }
  return false;
}

void MacroInfoSaver::deleteMacrosWithZeroExpansionLines() {
  for (auto it = macros.begin(); it != macros.end();) {
    if (it->second.expansions.empty()) {
      it = macros.erase(it);
    } else {
      ++it;
    }
  }
}

// Builds JSON array for all non-nested macros
nlohmann::json MacroInfoSaver::buildJson() const {
  nlohmann::json j = nlohmann::json::array();
  for (const auto &[name, data] : macros) {
    if (name == data.outermostMacroName && name == data.parentMacroName) {
      j.push_back(buildMacroJson(name, data));
    }
  }
  return j;
}

// MacroTracker
void MacroTracker::MacroDefined(const Token &MacroNameTok,
                                const MacroDirective *MD) {
  const MacroInfo *MI = MD->getMacroInfo();
  if (_skipMacro(MI))
    return;

  SourceLocation BeginLoc = MI->getDefinitionLoc();
  SourceLocation EndLoc = MI->getDefinitionEndLoc();
  FullSourceLoc BeginFullLoc(BeginLoc, SM);

  auto FileEntry = SM.getFileEntryRefForID(BeginFullLoc.getFileID());
  if (!FileEntry) {
    return;
  }

  std::string macroName = MacroNameTok.getIdentifierInfo()->getName().str();
  auto [beginLine, endLine] = _getDefLines(BeginLoc, EndLoc);
  std::string filePath = FileEntry->getName().str();

  MS.addMacroDefinition(macroName, filePath, beginLine, endLine);
}

void MacroTracker::MacroExpands(const Token &MacroNameTok,
                                const MacroDefinition &MD, SourceRange Range,
                                const MacroArgs *Args) {
  const MacroInfo *MI = MD.getMacroInfo();

  if (_skipMacro(MI))
    return;

  std::string macroName = MacroNameTok.getIdentifierInfo()->getName().str();

  std::vector<std::pair<const IdentifierInfo *, const Token *>>
      macroParamsArgs = collectMacroArgs(MI, Args);
  collectMacroParamLines(macroParamsArgs, MI);

  SourceLocation loc = Range.getBegin();
  FullSourceLoc FullStart(loc, SM);

  std::vector<MacroOneExpansionInfo> expansions;
  unsigned startLine = FullStart.getSpellingLineNumber();

  std::set<MacroCallLine> &macroNameAsArgAdditionalLines =
      MacroExpansionLines[macroName];
  if (!macroNameAsArgAdditionalLines.empty()) {
    auto firstCallLineIt = macroNameAsArgAdditionalLines.begin();
    if (startLine > firstCallLineIt->line) {
      startLine = firstCallLineIt->line;
      macroNameAsArgAdditionalLines.erase(firstCallLineIt);
    }
  }
  expansions.push_back(
      _getMacroExpansion(MI, Range, startLine, Args, macroName));

  // When a macro is passed as an argument, MacroExpands fires only once for it
  // regardless of how many times the body uses it
  if (!macroNameAsArgAdditionalLines.empty()) {
    for (const auto &p : macroNameAsArgAdditionalLines) {
      // Entries flagged with isCallFromArg=true in MacroExpansionLines mark
      // each additional call site that needs its own expansion
      if (p.isCallFromArg) {
        expansions.push_back(
            _getMacroExpansion(MI, Range, p.line, Args, macroName));
      }
    }
  }

  // determine parent macro by checking range containment
  std::string parent = findParentMacro(Range);

  if (parent.empty()) { // its empty when it is most outer
    parent = macroName;
    outermostCallerName = macroName;
  }

  parentCallerName = parent;
  for (auto &expansion : expansions) {
    expansionStack.emplace_back(macroName, Range);
    MS.addMacroExpansion(macroName, expansion, outermostCallerName,
                         parentCallerName);
  }
}

// Walks expansionStack in reverse to find the innermost macro whose range
// strictly contains Range
std::string MacroTracker::findParentMacro(const SourceRange &Range) {
  auto it = expansionStack.rbegin();
  while (it != expansionStack.rend()) {
    const SourceRange &Pr = it->second;

    bool beginsBefore =
        SM.isBeforeInTranslationUnit(Pr.getBegin(), Range.getBegin());
    bool endsAfter = SM.isBeforeInTranslationUnit(Range.getEnd(), Pr.getEnd());

    if (beginsBefore && endsAfter)
      return it->first; // found the parent

    auto next = expansionStack.erase(std::prev(it.base()));
    it = std::make_reverse_iterator(next);
  }
  return ""; // no enclosing macro — current expansion is outermost
}

// Function to collect all macro parameter lines of a macro invocation
void MacroTracker::collectMacroParamLines(
    const std::vector<std::pair<const IdentifierInfo *, const Token *>>
        &MacroParams,
    const MacroInfo *MI) {

  bool insideMacroCallArgs = false;
  int parenDepth = 0;
  const auto &tokens = MI->tokens();
  bool isCallFromArg = false;
  for (size_t i = 0; i < tokens.size(); ++i) {
    const Token &tok = tokens[i];
    // Skipping Inner macro call arguments
    if (skipInnerMacroCallArguments(tok, insideMacroCallArgs, parenDepth)) {
      continue;
    }

    // Parameters are identifiers, if current token is not identifier advance to
    // next token
    if (tok.is(tok::identifier) && !SM.isInSystemHeader(tok.getLocation())) {
      IdentifierInfo *II = tok.getIdentifierInfo();
      if (II && PP.getMacroInfo(II) && i + 1 < tokens.size() &&
          tokens[i + 1].is(tok::l_paren)) {
        // Enter inner macro arguments skipping mode
        insideMacroCallArgs = true;
        parenDepth = 0; // because '(' is next
        continue;
      }

      // Find if current token exists in parameter -> argument mapping
      for (const auto &param : MacroParams) {
        if (tok.getIdentifierInfo() == param.first) {
          // Skip inner macro arguments for inner macro call like x(6, 6) inside
          // macro (x is a macro name passed as an argument to outer macro call
          // : macro1 given as argument to macro call)
          IdentifierInfo *II = param.second->getIdentifierInfo();
          if (i + 1 < tokens.size() && !tokens[i + 1].is(tok::l_paren)) {
            isCallFromArg = true;
          }

          if (handleMacroNameFromArgument(tok, II, insideMacroCallArgs,
                                          parenDepth, isCallFromArg)) {
            break;
          }
        }
      }
    }
  }
}

bool MacroTracker::skipInnerMacroCallArguments(const Token &Tok,
                                               bool &insideMacroCallArgs,
                                               int &parenDepth) {
  if (!insideMacroCallArgs)
    return false;
  if (!Tok.is(tok::l_paren)) {
    insideMacroCallArgs = false;
  } else if (Tok.is(tok::l_paren)) {
    parenDepth++;
  } else if (Tok.is(tok::r_paren)) {
    parenDepth--;
    if (parenDepth == 0) {
      insideMacroCallArgs = false;
    }
  }

  return true;
}

bool MacroTracker::handleMacroNameFromArgument(const Token &Tok,
                                               IdentifierInfo *II,
                                               bool &insideMacroCallArgs,
                                               int &parenDepth,
                                               bool isCallFromArg) {
  if (II && PP.getMacroInfo(II)) {
    insideMacroCallArgs = true;
    parenDepth = 0;

    // Get real call line
    SourceLocation loc = Tok.getLocation();
    SourceLocation spellLoc = SM.getSpellingLoc(loc);
    unsigned line = SM.getSpellingLineNumber(spellLoc);

    MacroExpansionLines[II->getName().str()].insert(
        MacroCallLine{line, isCallFromArg});

    return true;
  }

  return false;
}

std::vector<std::pair<const IdentifierInfo *, const Token *>>
MacroTracker::collectMacroArgs(const MacroInfo *MI, const MacroArgs *Args) {
  std::vector<std::pair<const IdentifierInfo *, const Token *>> macroParamsArgs;
  unsigned numParams = MI->getNumParams();
  for (std::size_t i = 0; i < numParams; ++i) {
    const Token *argTokens = Args->getUnexpArgument(i);
    macroParamsArgs.push_back(std::make_pair(MI->params()[i], argTokens));
  }

  return macroParamsArgs;
}

std::pair<unsigned, unsigned>
MacroTracker::_getDefLines(const SourceLocation &BeginLoc,
                           const SourceLocation &EndLoc) {
  const LangOptions &LangOpts = PP.getLangOpts();
  SourceLocation RealEnd = Lexer::getLocForEndOfToken(EndLoc, 0, SM, LangOpts);

  FullSourceLoc BeginFullLoc(BeginLoc, SM);
  FullSourceLoc EndFullLoc(RealEnd, SM);

  unsigned beginLine = BeginFullLoc.getSpellingLineNumber();
  unsigned endLine = EndFullLoc.getSpellingLineNumber();

  return {beginLine, endLine};
}

bool MacroTracker::_skipMacro(const MacroInfo *MI) {
  if (!MI)
    return true;

  if (MI->isBuiltinMacro())
    return true;

  SourceLocation Loc = MI->getDefinitionLoc();
  if (SM.isInSystemHeader(Loc))
    return true;

  return false;
}

std::string MacroTracker::getArgumentText(const Token *argTokens) const {
  std::string argText;

  if (argTokens) {
    for (unsigned j = 0; argTokens[j].isNot(tok::eof); ++j) {
      std::string spelling = Lexer::getSpelling(
          argTokens[j], PP.getSourceManager(), PP.getLangOpts());
      ;
      argText += spelling;
      argText += " ";
    }
  }

  return argText;
}

MacroOneExpansionInfo
MacroTracker::_getMacroExpansion(const MacroInfo *MI, const SourceRange &Range,
                                 unsigned startLine, const MacroArgs *Args,
                                 const std::string &macroName) {
  MacroOneExpansionInfo expansion;
  SourceLocation StartLoc = Range.getBegin();

  auto FileEntry = SM.getFileEntryRefForID(SM.getFileID(StartLoc));
  if (FileEntry) {
    expansion.filePath = FileEntry->getName().str();
  } else {
    expansion.filePath = SM.getFilename(SM.getSpellingLoc(StartLoc)).str();
  }

  expansion.expansionLine = startLine;

  auto numParams = MI->getNumParams();
  for (unsigned i = 0; i < numParams; ++i) {
    const IdentifierInfo *ParamInfo = MI->params()[i];
    std::string paramName = ParamInfo->getName().str();
    const Token *ArgTokens = Args->getUnexpArgument(i);

    expansion.argumentsMap[paramName] = getArgumentText(ArgTokens);
  }

  return expansion;
}

// MacroTrackingAction
void MacroTrackingAction::ExecuteAction() {
  Preprocessor &PP = getCompilerInstance().getPreprocessor();
  SourceManager &SM = getCompilerInstance().getSourceManager();
  PP.addPPCallbacks(std::make_unique<MacroTracker>(PP, SM, MS));
  PP.EnterMainSourceFile();
  Token Tok;
  do {
    PP.Lex(Tok); // force preprocessing
  } while (Tok.isNot(tok::eof));
}

static cl::OptionCategory MyToolCategory("macro-parser options");

int main(int argc, const char **argv) {
  auto ExpectedParser = CommonOptionsParser::create(argc, argv, MyToolCategory);
  if (!ExpectedParser) {
    errs() << ExpectedParser.takeError();
    return 1;
  }
  CommonOptionsParser &OptionsParser = ExpectedParser.get();
  ClangTool Tool(OptionsParser.getCompilations(),
                 OptionsParser.getSourcePathList());

  appendExtraFlags(Tool, ExtraFlags);

  MacroInfoSaver MS;
  auto actionFactory = newFrontendActionFactoryWithArg<MacroTrackingAction>(MS);

  if (int result = Tool.run(actionFactory.get())) {
    errs() << "Error during tool execution\n";
    return result;
  }
  MS.writeToJson("macros.json");
}