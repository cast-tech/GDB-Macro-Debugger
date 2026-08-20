#include "calculator.h"

Calculator::Calculator() {
    DEBUG_PRINT("Calculator created");
}

int Calculator::add(int a, int b) {
    DEBUG_PRINT("Adding numbers");
    return a + b;
}

int Calculator::subtract(int a, int b) {
    DEBUG_PRINT("Subtracting numbers");
    return a - b;
}

int Calculator::multiply(int a, int b) {
    DEBUG_PRINT("Multiplying numbers");
    return a * b;
}

double Calculator::divide(int a, int b) {
    DEBUG_PRINT("Dividing numbers");
    return SAFE_DIVIDE(a, b);
}

