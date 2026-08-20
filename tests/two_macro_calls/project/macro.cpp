// Macro used twice in same function
#define SHOW_NUM(n) do { \
    std::cout << "Number: " << n << std::endl; \
} while (0)

#include <iostream>
int main() {
    int n = 1;
    SHOW_NUM(n);
    n = 2;
    SHOW_NUM(n);
    return 0;
}