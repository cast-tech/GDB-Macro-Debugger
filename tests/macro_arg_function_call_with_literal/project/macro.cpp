#include <iostream>

int square(int x) {
    return x * x;
}

#define CALL_AND_DOUBLE(func_call) ((func_call) * 2)

int main() {
    CALL_AND_DOUBLE(square(5));  // prints 50
}

