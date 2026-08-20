#include <iostream>
#define SHOW(x) \
	(std::cout << #x << " = " << (x) << "\n")

struct Obj {
    const Obj& log() const { std::cout << "log() called\n"; return *this; }
    int get() const { return 7000; }
};

int main() {
    Obj o;
    SHOW(o.log().get());
    return 0;
}

