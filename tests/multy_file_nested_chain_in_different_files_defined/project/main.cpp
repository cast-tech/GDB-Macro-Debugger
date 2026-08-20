#include "a.hpp"

int main() {
    MACRO_A();  // triggers A → B → C → D → E → F
    return 0;
}

