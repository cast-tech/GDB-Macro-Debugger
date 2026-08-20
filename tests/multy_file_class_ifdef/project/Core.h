// Core.h
#pragma once
#include <iostream>

// ================= CONFIGURATION =================
// Uncomment this line to enable the complex macro logic
#define ENABLE_ADVANCED_DEBUG
// =================================================

#ifdef ENABLE_ADVANCED_DEBUG

    // Internal helper used by the macro
    void logCriticalFailure(const char* file, int line, const char* expressionStr, const char* message);

    // THE COMPLEX MACRO
    // 1. It uses stringification (#expr) to convert code code text.
    // 2. It uses do-while(0) to wrap multiple statements safely.
    // 3. It performs two distinct actions inside the macro block.
    #define CRITICAL_ACTION_CHECK(expr, msg, backupCall) \
        do { \
            if (!(expr)) { \
                /* Action 1: Log the failure with metadata */ \
                logCriticalFailure(__FILE__, __LINE__, #expr, msg); \
                /* Action 2: Execute the provided backup recovery function */ \
                std::cout << ">>> Initiating backup procedure...\n"; \
                backupCall; \
            } \
        } while(0)

#else
    // In release mode, the macro evaporates completely.
    // Using do{}while(0) is safer than leaving it empty.
    #define CRITICAL_ACTION_CHECK(expr, msg, backupCall) do {} while(0)
#endif
