// Multiline macro calling multiple functions

#define PROCESS(x) do { \
    func1(x); \
    func2(x); \
} while(0)

#include <iostream>
void func1(int x) { std::cout << "func1: " << x << std::endl; }
void func2(int x) { std::cout << "func2: " << x << std::endl; }

int main() {
    int x = 42;
    PROCESS(x);
    return 0;
}