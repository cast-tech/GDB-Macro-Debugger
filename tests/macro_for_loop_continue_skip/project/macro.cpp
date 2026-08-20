// Multiline macro with continue

#define SKIP_ZERO(x) do { \
    if ((x) == 0) continue; \
    std::cout << x << std::endl; \
} while(0)

#include <iostream>
int main() {
    for (int i = -1; i <= 1; ++i) {
        SKIP_ZERO(i);
    }
    return 0;
}

