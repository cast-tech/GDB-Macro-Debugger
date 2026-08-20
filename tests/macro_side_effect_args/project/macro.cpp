#include <iostream>

#define MAX(a, b) ((a) > (b) ? (a) : (b))

int foo(const char* label, int x) {
    std::cout << label << ": foo(" << x << ")\n";
    return x;
}

int main() {
    int i = 1, j = 2;

    std::cout << "MAX(foo(\"i\", ++i), foo(\"j\", j++)): "
              << MAX(foo("i", ++i), foo("j", j++)) << "\n";

    return 0;
}

