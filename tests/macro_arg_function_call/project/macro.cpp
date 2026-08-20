#include <iostream>

int square(int x) {
    return x * x;
}

#define CALL_AND_PROCESS(func_call)         \
    do {                                    \
        int result = (func_call);           \
        std::cout << (result * 2) << '\n';  \
    } while (0)

int main() {
    int a = 3;
    CALL_AND_PROCESS(square(a + 2));  // (3 + 2)^2 = 25 → 25 * 2 = 50
}

