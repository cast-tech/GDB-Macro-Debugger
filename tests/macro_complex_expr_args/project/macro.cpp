#include <iostream>

#define MAX(a, b) ((a) > (b) ? (a) : (b))

int main() {
    int x = 10, y = 5;

    std::cout << "MAX((x++, x * 2), (y > 0 ? y + 1 : y - 1)): "
              << MAX((x++, x * 2), (y > 0 ? y + 1 : y - 1)) << "\n";

    return 0;
}

