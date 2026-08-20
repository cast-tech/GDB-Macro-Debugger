// Macro with side effects
#include <iostream>
#define PRINT_AND_INC(x) ({ \
    int z = 7; \
    std::cout << (x) << std::endl; \
    (x) + 1; \
})

int main() {
    int x = 5;
    int y = PRINT_AND_INC(x);
    return 0;
}
