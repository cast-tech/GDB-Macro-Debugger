#include <iostream>

#define DOUBLE_EXPR(x)           \
    do {                         \
        int y = ((x) * 2);       \
        std::cout << y << '\n';  \
    } while (0)

int main() {
    DOUBLE_EXPR(3 * 3 * 4); // prints 72
}


