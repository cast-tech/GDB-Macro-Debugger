#include "calculator.h"

int main() {
    Calculator calc;

    int x = 10, y = 5;

    std::cout << "Add: " << calc.add(x, y) << "\n";
    std::cout << "Subtract: " << calc.subtract(x, y) << "\n";
    std::cout << "Multiply: " << calc.multiply(x, y) << "\n";
    std::cout << "Divide: " << calc.divide(x, y) << "\n";
        

    return 0;
}

