#include <iostream>

int square(int x) {
    return x * x;
}

#define CALL_AND_PROCESS(expr)                            \
    do {                                                  \
        int value = (expr);                               \
        std::cout << "Original expression result: "       \
                  << value << std::endl;                  \
        int doubled = value * 2;                          \
        std::cout << "Doubled result: " << doubled << '\n';\
    } while (0)

int main() {
    int a = 2, b = 4;

    CALL_AND_PROCESS(square(a + 3) + square(b));  
    // = square(5) + square(4) = 25 + 16 = 41 → doubled = 82
}

