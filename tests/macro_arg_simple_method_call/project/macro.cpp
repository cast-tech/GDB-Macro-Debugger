#include <iostream>
#define SHOW(x) (std::cout << #x << " = " << (x) << "\n")

struct Obj {
    int get() const { return 42; }
};

int main() {
    Obj o;  // named object instead of temporary
    SHOW(o.get());
    return 0;
}
