// Macro in loop with continue
#define SKIP_IF_ODD(i) do { \
    if ((i)%2 != 0) continue; \
    std::cout << i << std::endl; \
} while (0)

#include <iostream>
int main() {
    for (int i = 0; i < 5; ++i) {
        SKIP_IF_ODD(i);
    }
    return 0;
}