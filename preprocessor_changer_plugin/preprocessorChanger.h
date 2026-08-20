#ifndef PREPROCESSOR_CHANGER_H
#define PREPROCESSOR_CHANGER_H

#include "clang/Basic/FileManager.h"
#include "clang/Basic/SourceLocation.h"
#include "clang/Basic/SourceManager.h"
#include "clang/Frontend/FrontendAction.h"
#include "clang/Lex/MacroArgs.h"
#include "clang/Lex/MacroInfo.h"
#include "clang/Lex/PPCallbacks.h"
#include "clang/Lex/Preprocessor.h"
#include "clang/Lex/Token.h"
#include "clang/Tooling/Tooling.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/raw_ostream.h"

#include <chrono>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
using namespace clang;
using namespace clang::tooling;
using namespace llvm;

// ---------------------------------------------------------------------------
// Profiling helpers
// ---------------------------------------------------------------------------

// Lightweight accumulated timer: accumulates durations per-name and prints at
// end if requested.
struct AccumTimers {
  static std::unordered_map<std::string, std::chrono::nanoseconds> totals;
  static std::mutex mu;
};

struct ScopedAccumTimer {
  const char *name;
  std::chrono::steady_clock::time_point start;
  explicit ScopedAccumTimer(const char *n)
      : name(n), start(std::chrono::steady_clock::now()) {}
  ~ScopedAccumTimer() {
    auto dur = std::chrono::steady_clock::now() - start;
    std::lock_guard<std::mutex> lk(AccumTimers::mu);
    AccumTimers::totals[std::string(name)] +=
        std::chrono::duration_cast<std::chrono::nanoseconds>(dur);
  }
};

// Prints accumulated timers to stdout/stderr if PREPROC_PROFILE_LOG is set.
void print_accum_timers_if_requested();

// ---------------------------------------------------------------------------
// Macro argument source tracking
// ---------------------------------------------------------------------------

// MacroArgSourceInfo
//  fields:
//   0: unsigned     — real arg use line (inside #define body, direct use)
//   1: std::string  — macro name in which arg is directly used
//   2: unsigned     — line in PARENT macro body where nested macro was called
//   3: std::string  — expanded token value
// Single line of macro-arg source info (moved out of nested scope)
struct MacroArgSourceLine {
  unsigned realUseLine;
  std::string macroName;
  unsigned parentCallLine;
  std::string expandedToken;

  MacroArgSourceLine() = default;
  MacroArgSourceLine(unsigned realUseLine_, std::string macroName_,
                     unsigned parentCallLine_, std::string expandedToken_)
      : realUseLine(realUseLine_), macroName(macroName_),
        parentCallLine(parentCallLine_), expandedToken(expandedToken_) {}
};

struct MacroArgSourceInfo {
  MacroArgSourceInfo() {}
  MacroArgSourceInfo(const std::vector<MacroArgSourceLine> &lines)
      : lines(lines) {}
  std::vector<MacroArgSourceLine> lines;
};

// Represents a macro call site line and whether it was a call-from-argument
struct MacroCallLine {
  unsigned line;
  bool isCallFromArg;

  bool operator<(const MacroCallLine &other) const { return line < other.line; }
};

using ArgBindings = std::map<std::string, std::vector<Token>>;
using ArgRealLineInfo = std::vector<MacroArgSourceLine>;

// Maps a macro name to: (call line, parent-call-line chain, call file,
// additional (line, isMacroArg) entries for repeated calls as an argument).
struct MacroExpansionInfo {
  unsigned callLine = 0;
  std::vector<unsigned> parentChain;
  std::string callFile;
  std::vector<MacroCallLine> extraCalls;
};

using MacroExpansionMap = std::unordered_map<std::string, MacroExpansionInfo>;

// Entry representing a macro expansion on the expansion stack
struct ExpansionEntry {
  std::string name;
  SourceRange range;
  ExpansionEntry() = default;
  ExpansionEntry(std::string name_, SourceRange range_)
      : name(std::move(name_)), range(range_) {}
};

// ---------------------------------------------------------------------------
// MacroCallbacks
// ---------------------------------------------------------------------------

class MacroCallbacks : public PPCallbacks {
public:
  explicit MacroCallbacks(Preprocessor &PP);

  // PPCallbacks::MacroDefined — records the definition start line and flags
  // multi-line macros (those with a `\` between name and body).
  void MacroDefined(const Token &MacroNameTok,
                    const MacroDirective *MD) override;

  // PPCallbacks::MacroExpands — records call line, parent macro chain, and
  // call file for every expansion; for outermost function-like calls
  // drives collectMacroArgSourceInfo to gather argument source locations.
  void MacroExpands(const Token &MacroNameTok, const MacroDefinition &MD,
                    SourceRange Range, const MacroArgs *Args) override;

  // Walks expansionStack in reverse, returns names of all macros whose
  // source range strictly contains Range, and evicts entries that no
  // longer enclose the current position.
  std::vector<std::string> collectParentMacros(const SourceRange &Range);

  const MacroExpansionMap &getMacroExpansionLines() const {
    return macroExpansionLines;
  }
  const MacroArgSourceInfo &getArgsRealLines() const { return argsRealLines; }
  const std::unordered_map<std::string, unsigned> &getHasEmptyLine() const {
    return hasEmptyLine;
  }
  const std::unordered_map<std::string, unsigned> &getMacroDefStarts() const {
    return macroDefstarts;
  }

  void setArgsRealLines(const MacroArgSourceInfo &argsRealLines) {
    this->argsRealLines = argsRealLines;
  }
  void setMacroExpansionLines(const MacroExpansionMap &macroExpansionLines) {
    this->macroExpansionLines = macroExpansionLines;
  }

private:
  Preprocessor &PP;
  SourceManager &SM;

  MacroExpansionMap macroExpansionLines;
  MacroArgSourceInfo argsRealLines;

  std::vector<ExpansionEntry> expansionStack;
  std::unordered_map<std::string, unsigned> hasEmptyLine;
  std::unordered_map<std::string, unsigned> macroDefstarts;

  // Helper to update macroExpansionLines and expansionStack when a valid
  // expansion location is encountered.
  void updateExpansionMap(const PresumedLoc &PLoc, bool isNotSystemHeader,
                          const SourceRange &Range,
                          const std::string &macroName,
                          const FullSourceLoc &FullStart,
                          const PresumedLoc &MacroCallLoc);

  // Helper to handle function-like macro expansions and gather argument source
  // info for outermost expansions.
  void processFunctionLikeExpansion(const MacroInfo *MI, const MacroArgs *Args,
                                    const SourceLocation &Loc,
                                    const std::string &macroName,
                                    const SourceRange &Range);

  SourceRange outermostRange;
  bool isInOutermost = false;
};

// ---------------------------------------------------------------------------
// PreprocessAction
// ---------------------------------------------------------------------------

class PreprocessAction : public PreprocessorFrontendAction {
public:
  explicit PreprocessAction(llvm::raw_ostream &OS) : OS(OS) {}

protected:
  void ExecuteAction() override;

private:
  llvm::raw_ostream &OS;
  Preprocessor *PP;
  SourceManager *SM;
  MacroExpansionMap macroExpansionLines;
  std::string prevMacroName = "";
  std::unordered_map<std::string, unsigned> hasEmptyLine;
  std::unordered_map<std::string, unsigned> macroDefstarts;
  std::vector<unsigned> prevNestedChain;

  unsigned macroRedoneCallLine = 0;
  std::string macroRedoneMacroName = "";
  unsigned beforeCall = 0;
  unsigned call = 0;

  // Lexes all preprocessed tokens and calls AddNewLineMacroExpandLineComment
  // to inject #line directives around macro expansions.
  void PrintPreprocessedTokens(MacroCallbacks &CB);

  // Per-token dispatch: determines whether the current token is inside a
  // macro expansion, computes its spelling line, and delegates to
  // AddComment or EndMacroExpansion as appropriate.
  void AddNewLineMacroExpandLineComment(
      Token &Tok, bool &insideMacroExpansion, unsigned &sameMacroCallLine,
      unsigned &prevMacroLine, bool &lastMacroLine, llvm::StringRef TokenText,
      bool prevTokTextHasNewLine, unsigned &prevMaxLine, MacroCallbacks &CB);

  // Emits a `#line callLine [parents] "callFile" defLine "defFile"`
  // directive; optionally prefixes with `\` for multi-line macro
  // continuations.
  void addLineInfo(const std::vector<unsigned> &nestedChain,
                   unsigned &sameMacroCallLine, unsigned currMacroCallLine,
                   unsigned currMacroLine, const std::string &expandedFilename,
                   const std::string &macroDefintionFileName,
                   bool addSlash = false);

  // When a macro that appears multiple times as an argument is re-entered,
  // updates macroExpansionLines with the next queued call line so
  // subsequent #line directives are correct.
  void setCorrectCallLineForMacroCallInArg(const std::string &macroNameStr,
                                           unsigned currMacroLine,
                                           MacroCallbacks &CB);

  // Emits `#start<callLine>`, handles the addSlash edge case for sibling
  // macros sharing a parent chain, and calls addLineInfo for the current
  // definition line.
  void AddComment(const Token &Tok, bool &insideMacroExpansion,
                  unsigned &sameMacroCallLine, unsigned currMacroLine,
                  unsigned &prevMacroLine, const std::string &macroNameStr,
                  std::vector<unsigned> &nestedChain,
                  const std::string &expandedFilename,
                  const std::string &macroDefintionFileName,
                  bool prevTokTextHasNewLine, MacroCallbacks &CB);

  void MacroTokenTextHasNewLine(
      llvm::StringRef TokenText,
      const MacroExpansionInfo &currMacroCallLineAndPreviousCallLines,
      llvm::StringRef ExpandedFilename, unsigned currMacroLine,
      const std::string &definedFileName);

  // Unwinds macro expansion layers to reach the file spelling location,
  // then extracts and returns the raw source text of the token.
  llvm::StringRef getTokenText(const SourceLocation &Loc);

  // Corrects macroNameStr when the immediate macro name resolves to a
  // parameter (e.g. op##num()) by climbing one expansion level to the
  // actual enclosing macro.
  void setRealMacroLocAndName(SourceLocation &Loc, std::string &macroNameStr);

  // Returns the body line recorded in the first entry of argsRealLines, or
  // 0 if the list is empty.
  unsigned _getArgLine(const MacroArgSourceInfo &argsRealLines);

  // Removes the consumed front entry from argsRealLines after its line
  // number has been applied to a token.
  void _removeUsedLine(MacroArgSourceInfo &argsRealLines);

  // If the front entry of argsRealLines matches the current token's
  // spelling text, overrides currMacroLine and macroNameStr with the
  // recorded argument source location.
  void _setCorrectMacroArgLine(unsigned &currMacroLine,
                               MacroArgSourceInfo &argsRealLines,
                               std::string &macroNameStr,
                               llvm::StringRef TokenText);

  // Counts newlines in the file buffer to return the total line count —
  // used to detect when a macro token's spelling line exceeds the file
  // length.
  unsigned getMaxLineNumberForFile(const PresumedLoc &MacroDefLoc);

  void reportFileNotFoundWarning(const PresumedLoc &PLoc);
  void reportMacroNameExtractionWarning(const SourceLocation &Loc);

  const FileEntry *getFileEntryFromPresumedLoc(const PresumedLoc &PLoc);

  std::string getFileNameOfMacroDefintion(const PresumedLoc &MacroDefLoc);

  void EndMacroExpansion(unsigned &prevMacroLine);

  bool containsNewline(llvm::StringRef TokenText);

  // Helpers for AddNewLineMacroExpandLineComment
  void refreshCallbackSnapshots(MacroCallbacks &CB,
                                MacroArgSourceInfo &outArgsRealLines,
                                SourceLocation &Loc, PresumedLoc &CallSiteLoc,
                                SourceLocation &ExpansionLoc,
                                std::string &macroNameStr);

  void accessMacroDataForMacro(const std::string &macroNameStr,
                               unsigned &currMacroCallLine,
                               std::vector<unsigned> &nestedChain,
                               std::string &expandedFilename);

  void computeMacroContext(const SourceLocation &Loc, SourceLocation &DefLoc,
                           PresumedLoc &MacroDefLoc,
                           std::string &macroDefintionFileName,
                           unsigned &currMacroLine, unsigned &maxLine);

  void handleMacroArgExpansion(const SourceLocation &Loc,
                               unsigned &currMacroLine,
                               MacroArgSourceInfo &argsRealLines,
                               std::string &macroNameStr,
                               llvm::StringRef TokenText, MacroCallbacks &CB);
};

// ---------------------------------------------------------------------------
// ActionFactory
// ---------------------------------------------------------------------------

class ActionFactory : public tooling::FrontendActionFactory {
public:
  explicit ActionFactory(llvm::raw_ostream &OS) : OS(OS) {}

  std::unique_ptr<FrontendAction> create() override {
    return std::make_unique<PreprocessAction>(OS);
  }

private:
  llvm::raw_ostream &OS;
};

#endif