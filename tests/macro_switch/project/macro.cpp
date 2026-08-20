// Macro with switch-case logic
#define CHECK_STATUS(s) do { \
    switch (s) { \
        case 0: std::cout << "OK\n"; break; \
        case 1: std::cout << "Warning\n"; break; \
        default: std::cout << "Error\n"; \
    } \
} while (0)

#include <iostream>
int main() {
    char st = 1;
    CHECK_STATUS(st);
    return 0;
}
