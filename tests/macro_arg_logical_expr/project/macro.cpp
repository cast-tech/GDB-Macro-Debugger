#include <iostream>
#define PRINT(x) (std::cout << (x) << "\n")

bool foo() {
    std::cout << "foo() called\n";
    return true;
}

int main() {
    int a = 0;
    PRINT((a || foo()));  // macro receives full short-circuit logic
    return 0;
}

