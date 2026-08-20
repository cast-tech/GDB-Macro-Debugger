#include <iostream>
#define SHOW(x) \
	(std::cout << #x << " = " << (x) << "\n")

struct Obj {
    int get() const { return 7000; }
};

int main() {
    Obj obj;
    Obj* ptr = &obj;
    SHOW(ptr->get());
    return 0;
}
