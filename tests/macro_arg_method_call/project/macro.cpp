#include <iostream>

#define LOG(x) (std::cout << #x << " = " << (x) << "\n")

struct Data {
    int value = 10;

    int& get() {
        std::cout << "get() called\n";
        value += 5;  // mutate state for effect
        return value;
    }
};

struct Wrapper {
    Data d;

    Data* operator->() {
        std::cout << "operator->() called\n";
        return &d;
    }
};

int main() {
    Wrapper w;

    // Complex macro argument: operator->, method call, state change, and arithmetic
    LOG(w->get() * 2);  // expands to: std::cout << "w->get() * 2 = " << (w->get() * 2) << "\n";

    return 0;
}
