#ifndef EXTRAFLAGSHELPER_H
#define EXTRAFLAGSHELPER_H

#include <clang/Tooling/Tooling.h>
#include <string>

// Helper function to append extra flags to a ClangTool
void appendExtraFlags(clang::tooling::ClangTool &Tool,
                      const std::string &ExtraFlags);

#endif
