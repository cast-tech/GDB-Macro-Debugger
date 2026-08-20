#include <iostream>

#define IS_EVEN(x) ((x)%2==0)

#define CHECK_EVEN(x) \
    if(IS_EVEN(x)) std::cout << x << " is even\n"; \
    else std::cout << x << " is odd\n";

#define CHECK_NUMS() \
    CHECK_EVEN(3) \
    CHECK_EVEN(4) \
    CHECK_EVEN(7)

int main() {
    CHECK_NUMS();
    return 0;
}
