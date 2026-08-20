#include <iostream>
#define INVERT(x) \
	(~(x))

int main() {
    int a = 5;
    INVERT(a = 3);
    std::cout << "a = " << a << "\n";
    return 0;
}

