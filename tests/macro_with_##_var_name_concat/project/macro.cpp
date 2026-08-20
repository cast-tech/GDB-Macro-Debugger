#include <iostream>

#define MAKE_VAR(name, num) name##num

#define INIT_AND_PRINT(num)                \
    int MAKE_VAR(value, num) = num * 10;   \
    std::cout << "value" #num " = " << MAKE_VAR(value, num) << std::endl;

int main() {
    INIT_AND_PRINT(1);
    INIT_AND_PRINT(2);
    INIT_AND_PRINT(3);
}
