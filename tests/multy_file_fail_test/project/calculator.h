#ifndef CALCULATOR_H
#define CALCULATOR_H

#include <iostream>
#include <stdexcept>

// --- Macros ---

// Debug print macro
#define DEBUG_PRINT(msg) \
    do { std::cout << "[DEBUG] " \
        << msg << std::endl; } while (0)

// Safe divide macro
#define SAFE_DIVIDE(a, b) \
    ((b) == 0 ? \
    throw std::runtime_error("Division by zero") : (static_cast<double>(a) / (b)))

// Calculator class
class Calculator {
public:
    Calculator();

    int add(int a, int b);
    int subtract(int a, int b);
    int multiply(int a, int b);
    double divide(int a, int b);
};

#endif // CALCULATOR_H


