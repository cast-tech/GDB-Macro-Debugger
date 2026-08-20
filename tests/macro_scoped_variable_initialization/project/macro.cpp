//  Macro with initialization and scope
#define SCOPED_VAR do { \
    int temp = 123; \
    std::cout << "Scoped: " << temp << std::endl; \
} while (0)

#include <iostream>
int main() {
    SCOPED_VAR;
    return 0;
}
