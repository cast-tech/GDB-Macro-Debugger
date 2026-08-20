// Multiline conditional macro
#define CHECK_AND_PRINT(x) do { \
    if ((x) > 0) { \
        std::cout << "Positive\n"; \
    } else { \
        std::cout << "Non-positive\n"; \
    } \
} while (0)

#include <iostream>
int main() {
    int x = -1;
    CHECK_AND_PRINT(x);
    return 0;
}