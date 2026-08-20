
// Macro setting multiple fields
#define SET_COORD(p, a, b) do { \
    (p).x = (a); \
    (p).y = (b); \
} while(0)

struct Point { int x, y; };
int main() {
    Point p;
    SET_COORD(p, 3, 4);
    return 0;
}


