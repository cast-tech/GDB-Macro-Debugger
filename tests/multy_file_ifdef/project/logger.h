// logger.h
#pragma once
#include "config.h"
#include <string>

// Internal function declaration (the "back end" of the macro)
void internal_log(const char* file, int line, const std::string& message);

// The Macro Definition
#ifdef ENABLE_DEBUG
    // If enabled, expand to the internal function call
    // We pass __FILE__ and __LINE__ automatically
    #define LOG_DEBUG(msg) internal_log(__FILE__, __LINE__, msg)
#else
    // If disabled, expand to nothing (no code generated)
    #define LOG_DEBUG(msg) 
#endif
