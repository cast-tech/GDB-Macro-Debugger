#include <iostream>
#define PRINT_VAR(name) \
    std::cout << #name << " = " << name << std::endl;\
    std::cout << #name << " = " << name << std::endl;\
    std::cout << #name << " = " << name << std::endl;\
    std::cout << #name << " = " << name << std::endl;
#define DEF_AND_PRINT(prefix, id) \
    int prefix##id = id; \
    PRINT_VAR(prefix##id)

int main() {
    DEF_AND_PRINT(num, 10);
}