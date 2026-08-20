// Core.cpp
#include "Core.h"

#ifdef ENABLE_ADVANCED_DEBUG
void logCriticalFailure(const char* file, int line, const char* expressionStr, const char* message) {
    std::cerr << "\n[CRITICAL FAILURE]!!!\n"
              << "Location: " << file << ":" << line << "\n"
              << "Failed Expression: [" << expressionStr << "]\n"
              << "Message: " << message << "\n"
              << "------------------------\n";
}
#endif
