// logger.cpp
#include <iostream>
#include "logger.h"

void internal_log(const char* file, int line, const std::string& message) {
    // Formatting the output: [File:Line] Message
    std::cout << "[DEBUG] " << file << ":" << line << " >> " << message << std::endl;
}
