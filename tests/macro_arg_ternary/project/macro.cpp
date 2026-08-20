#include <iostream>

#define SQUARE(x) ((x) * (x)); \
	int y = (x) * (x);

int main() {
    int a = 3;
    SQUARE(a > 2 ? 4 : 5);
    return 0;
}

