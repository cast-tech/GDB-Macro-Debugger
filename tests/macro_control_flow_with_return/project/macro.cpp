// Macro expanding to function body

#include <iostream>
#define RETURN_NEGATIVE(n) do { \
    n += 5;  \
    std::cout << n; \
    return -(n); \
} while (0)

int negate(int n) {
    RETURN_NEGATIVE(n);
}

int main() {
    std::cout << negate(7) << std::endl;
    return 0;
}
