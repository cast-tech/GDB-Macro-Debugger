#include <iostream>
#define GET(x) \
    ((x) + 1); \
    std::cout << "\n";

struct Inner { int x = 10001; };
struct Outer { Inner inner; };

int main() {
    Outer o;
    GET(o.inner.x);
    return 0;
}
