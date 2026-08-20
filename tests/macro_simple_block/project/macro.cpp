// Macro using just {} (no do-while)
#include <iostream>
#define SIMPLE_BLOCK { \
    std::cout << "Simple block" << std::endl;\
    int x = 7;  \
    int y = 8;  \
    int z = 10;  \
    std::cout << x << y << z; \
} \

int main() {
    if (true)
        SIMPLE_BLOCK  // legal but dangerous if someone adds `else`
    return 0;
}