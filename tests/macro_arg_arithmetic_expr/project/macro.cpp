#include <iostream>

#define PRINT_DOUBLE(a)        \
    do {                       \
        int b = (a);           \
        std::cout << 2 * b;    \
    } while (0)

int main() {
    int x = 7;
    PRINT_DOUBLE(x + 5);  // prints 24 because (7 + 5)*2 = 24
}

