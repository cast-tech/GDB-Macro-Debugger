#include <iostream>

#define SQUARE(x) ((x)*(x))
#define PRINT_SQUARE(x) std::cout << "Square: " << SQUARE(x) << "\n"
#define PRINT_INFO(x)               \
    do {                             \
        std::cout << "Value: " << x << "\n"; \
        PRINT_SQUARE(x);             \
    } while(0)

int main() {
    PRINT_INFO(8);
    return 0;
}
