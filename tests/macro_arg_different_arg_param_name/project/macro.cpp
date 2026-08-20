#include <iostream>

#define PRINT_DOUBLE(a)        \
    do {                       \
        int b = (a);           \
        std::cout << 2 * b;    \
    } while (0)

int main() {
    int x = 7;
    PRINT_DOUBLE(x); // prints 14
}

