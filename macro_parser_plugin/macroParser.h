#ifndef MACRO_PARSER_H
#define MACRO_PARSER_H

#include "clang/Basic/SourceLocation.h"
#include "clang/Basic/SourceManager.h"
#include "clang/Frontend/FrontendAction.h"
#include "clang/Lex/MacroArgs.h"
#include "clang/Lex/PPCallbacks.h"
#include "clang/Lex/Preprocessor.h"
#include "clang/Tooling/Tooling.h"

#include "json.hpp"

#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
using json = nlohmann::json;
using namespace clang;
using namespace clang::tooling;
using namespace llvm;

struct MacroInfoFields {
  inline static constexpr std::string_view name = "name";
  inline static constexpr std::string_view file = "file";
  inline static constexpr std::string_view outerMacro = "Outer Macro Name";
  inline static constexpr std::string_view parent = "Parent Macro Name";
  inline static constexpr std::string_view definitionStartLine =
      "definition_start_line";
  inline static constexpr std::string_view definitionEndLine =
      "definition_end_line";
  inline static constexpr std::string_view expansionLines = "expansion_lines";
  inline static constexpr std::string_view nestedMacros = "nested_macros";
};

struct MacroExpansionInfoFields {
  inline static constexpr std::string_view file = "file";
  inline static constexpr std::string_view line = "line";
  inline static constexpr std::string_view argumentMapping = "argument_mapping";
};

struct MacroOneExpansionInfo {
  std::string filePath;
  unsigned expansionLine;
  std::unordered_map<std::string, std::string> argumentsMap;
};

struct MacroInfos {
  std::string outermostMacroName;
  std::string parentMacroName;
  std::string filePath;
  unsigned defStartLine = 0;
  unsigned defEndLine = 0;
  std::vector<MacroOneExpansionInfo> expansions;
};

// Represents a macro call site line and whether it was a call-from-argument
struct MacroCallLine {
  unsigned line;
  bool isCallFromArg;

  bool operator<(const MacroCallLine &other) const { return line < other.line; }
};

// MacroInfoSaver — accumulates macro definitions/expansions and emits JSON
class MacroInfoSaver {
public:
  // macro_name -> outermostMacroName, parentMacroName, filePath, defStartLine,
  // defEndLine, expansions
  using MacroMultimap = std::multimap<std::string, MacroInfos>;

  /* Here key -> macro name, {MacroInfos: outermostMacroName - the most outer
  macro name, macroName -> parent macro name, ...} */
  void addMacroDefinition(const std::string &macroName,
                          const std::string &filePath, unsigned startLine,
                          unsigned endLine);

  void addMacroExpansion(const std::string &macroName,
                         const MacroOneExpansionInfo &expansion,
                         const std::string &outermostCaller,
                         const std::string &parentCaller);

  nlohmann::json buildMacroJson(const std::string &macroName,
                                const MacroInfos &data) const;

  void writeToJson(const std::string &file);

private:
  MacroMultimap macros;
  std::string outermostCallerName;
  std::string parentCallerName;

private:
  void insertExpansion(MacroMultimap::iterator foundCurrExpandedMacroNameKey,
                       const std::string &macroName,
                       const MacroOneExpansionInfo &expansion);

  bool checkExpInDefinitionRange(const std::string &macroName,
                                 const MacroInfos &data,
                                 const std::string &innerName,
                                 const MacroInfos &innerData,
                                 const MacroOneExpansionInfo &innerExp,
                                 nlohmann::json &nestedArray) const;

  // The case when the argument is macro call
  bool checkInExpansionLines(const std::string &macroName,
                             const MacroInfos &data,
                             const std::string &innerName,
                             const MacroInfos &innerData,
                             const MacroOneExpansionInfo &innerExp,
                             nlohmann::json &nestedArray) const;

  void deleteMacrosWithZeroExpansionLines();

  // Builds JSON array for all non-nested macros
  nlohmann::json buildJson() const;

  nlohmann::json buildExpansionJson(
      const std::vector<MacroOneExpansionInfo> &expansions) const;
  nlohmann::json buildNestedMacrosJson(const std::string &macroName,
                                       const MacroInfos &data) const;
};

// MacroTracker — PPCallbacks that records macro definitions and expansions
class MacroTracker : public PPCallbacks {
public:
  explicit MacroTracker(Preprocessor &PP, SourceManager &SM, MacroInfoSaver &MS)
      : PP(PP), SM(SM), MS(MS) {}

  void MacroDefined(const Token &MacroNameTok,
                    const MacroDirective *MD) override;

  void MacroExpands(const Token &MacroNameTok, const MacroDefinition &MD,
                    SourceRange Range, const MacroArgs *Args) override;

  // Walks expansionStack in reverse to find the innermost macro whose range
  // strictly contains Range
  std::string findParentMacro(const SourceRange &Range);

  // Function to collect all macro parameter lines of a macro invocation
  void collectMacroParamLines(
      const std::vector<std::pair<const IdentifierInfo *, const Token *>>
          &MacroParams,
      const MacroInfo *MI);

  bool skipInnerMacroCallArguments(const Token &Tok, bool &insideMacroCallArgs,
                                   int &parenDepth);

  bool handleMacroNameFromArgument(const Token &Tok, IdentifierInfo *II,
                                   bool &insideMacroCallArgs, int &parenDepth,
                                   bool isCallFromArg = false);

  std::vector<std::pair<const IdentifierInfo *, const Token *>>
  collectMacroArgs(const MacroInfo *MI, const MacroArgs *Args);

private:
  Preprocessor &PP;
  SourceManager &SM;
  MacroInfoSaver &MS;
  std::vector<std::pair<std::string, SourceRange>> expansionStack;
  std::string outermostCallerName = "";
  std::string parentCallerName = "";
  unsigned tokenCount = 0;
  std::unordered_map<std::string, std::set<MacroCallLine>> MacroExpansionLines;

  std::pair<unsigned, unsigned> _getDefLines(const SourceLocation &BeginLoc,
                                             const SourceLocation &EndLoc);

  bool _skipMacro(const MacroInfo *MI);

  MacroOneExpansionInfo _getMacroExpansion(const MacroInfo *MI,
                                           const SourceRange &Range,
                                           unsigned startLine,
                                           const MacroArgs *Args,
                                           const std::string &macroName);

  std::string getArgumentText(const Token *argTokens) const;
};

// MacroTrackingAction — frontend action that drives the preprocessor
class MacroTrackingAction : public PreprocessorFrontendAction {
public:
  explicit MacroTrackingAction(MacroInfoSaver &MS) : MS(MS) {}

protected:
  void ExecuteAction() override;

private:
  MacroInfoSaver &MS;
};

// Generic FrontendActionFactory for actions taking a single constructor arg
template <typename ActionType>
class SimpleFrontendActionFactory : public tooling::FrontendActionFactory {
public:
  explicit SimpleFrontendActionFactory(MacroInfoSaver &MS) : MS(MS) {}

  std::unique_ptr<FrontendAction> create() override {
    return std::make_unique<ActionType>(MS);
  }

private:
  MacroInfoSaver &MS;
};

template <typename ActionType>
std::unique_ptr<tooling::FrontendActionFactory>
newFrontendActionFactoryWithArg(MacroInfoSaver &MS) {
  return std::make_unique<SimpleFrontendActionFactory<ActionType>>(MS);
}

#endif