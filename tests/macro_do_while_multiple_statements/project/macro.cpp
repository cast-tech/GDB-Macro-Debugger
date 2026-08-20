#include <iostream>

// This macro increments the variable, squares it, and prints the result
#define MODIFY_AND_PRINT(var)                  \
    do {                                       \
        ++(var);                               \
        int __squared = (var) * (var);         \
        std::cout << "[macro] squared = "      \
                  << __squared << '\n';        \
    } while (0)

int main() {
    int x = 4;

    MODIFY_AND_PRINT(x);  // x becomes 5, squared is 25
    std::cout << "x after macro = " << x << '\n'; // x = 5
}

