#include <iostream>

#define PRINT_VAL(i) std::cout << i << "\n";
#define LOOP_PRINT(n) \
    for(int i=1;i<=n;i++) PRINT_VAL(i)

int main() {
    LOOP_PRINT(5);
    return 0;
}

