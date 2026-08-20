//  Macro with Multiple Statements
#define DO_STUFF(a) do { \
    int y = a + 1; \
    a = y * 2; \
} while(0)

int main() {
    int a = 3;
    DO_STUFF(a);
    return a;
}
