#ifndef MACRO_ARG_ANALYSIS_H
#define MACRO_ARG_ANALYSIS_H

// Pulls in ArgBindings, ArgRealLineInfo, MacroExpansionMap, and the clang
// types (Preprocessor, SourceManager, MacroInfo, MacroArgs) these functions
// operate on.
#include "preprocessorChanger.h"

// Builds an ArgBindings map from the preprocessor-produced MacroArgs* at a
// top-level call site, mapping each parameter name to its raw token
// sequence.
ArgBindings collectMacroArgs(const MacroInfo *MI, const MacroArgs *Args,
                             Preprocessor &PP, SourceManager &SM);

// Recursively walks a macro body, classifies each identifier as a parameter
// or nested macro call, and appends (bodyLine, macroName, callLine,
// expandedText) tuples to result.
void collectMacroArgSourceInfo(MacroExpansionMap &macroExpansionLines,
                               const MacroInfo *MI,
                               const std::string &macroName,
                               ArgBindings &bindings, unsigned callLine,
                               Preprocessor &PP, const SourceManager &SM,
                               ArgRealLineInfo &result,
                               bool isMacroArg = false);

#endif // MACRO_ARG_ANALYSIS_H