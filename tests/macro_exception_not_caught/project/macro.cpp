// Multiline macro with try-catch

#define TRY_DIVIDE(x, y) do { \
    try { \
        if ((y) == 0) throw "Divide by zero"; \
        std::cout << "Result: " << ((x) / (y)) << std::endl; \
    } catch (...) { \
        std::cout << "Caught exception\n"; \
    } \
} while (0)

#include <iostream>
int main() {
    int x = 10;
    int y = 10;
    TRY_DIVIDE(x, y);
    return 0;
}
