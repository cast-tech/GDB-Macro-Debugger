#ifndef MACROS1_H
#define MACROS1_H

#include <iostream>

// Simple macro to print a value
#define PRINT_VAL(x) std::cout << "[PRINT_VAL] " << #x << " = " << (x) << std::endl;

// Macro to concatenate identifiers
#define CONCAT(a, b) a##b

// Complex multi-line macro
#define COMPLEX_OPERATION(a, b)           \
    do {                                  \
        int result = (a) * (b);          \
        std::cout << "[COMPLEX_OPERATION] " << (a) << " * " << (b) << " = " << result << std::endl; \
    } while(0)

#endif
