#include "extra_flags_helper.h"
#include <clang/Tooling/ArgumentsAdjusters.h>
#include <clang/Tooling/CommonOptionsParser.h>
#include <llvm/ADT/SmallVector.h>
#include <llvm/Support/CommandLine.h>

void appendExtraFlags(clang::tooling::ClangTool &Tool,
                      const std::string &ExtraFlags) {
  if (!ExtraFlags.empty()) {
    llvm::BumpPtrAllocator Alloc;
    llvm::StringSaver Saver(Alloc);
    llvm::SmallVector<const char *, 16> ExtraArgs;

    llvm::cl::TokenizeGNUCommandLine(ExtraFlags, Saver, ExtraArgs);

    std::vector<std::string> ExtraArgsStr;
    for (const char *Arg : ExtraArgs) {
      ExtraArgsStr.emplace_back(Arg);
    }

    clang::tooling::ArgumentsAdjuster Adjuster =
        clang::tooling::getInsertArgumentAdjuster(
            ExtraArgsStr, clang::tooling::ArgumentInsertPosition::END);

    Tool.appendArgumentsAdjuster(Adjuster);
  }
}
