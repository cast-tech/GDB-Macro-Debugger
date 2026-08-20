#include <iostream>
#define RESULT(x) \
       	((x) * 2); \
	std::cout << "\n";

int func() { return 2100; }

int main() {
    int (*fp)() = func;
    RESULT(fp());
    return 0;
}
