#include <iostream>
#define TEST(x) \
    ((x) ? "true" : "false"); \
    std::cout << "hello";

int main() {
    int mask = 0b1010;
    int flag = 0b0010;
    TEST(mask & flag);
    return 0;
}
