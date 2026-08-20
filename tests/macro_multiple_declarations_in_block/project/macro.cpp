// Macro wrapping multiple declarations
#define DECLARE_VARS do { \
    int a = 1; \
    int b = 2; \
    int c = a + b; \
    std::cout << c << std::endl; \
} while(0)

#include <iostream>
int main() {
    DECLARE_VARS;
    return 0;
}
