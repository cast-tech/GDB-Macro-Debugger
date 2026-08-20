// Multiline macro
#define MULTILINE do { \
    int a = 5; \
    int b = 6; \
    a += b; \
} while(0)

int main() {
    MULTILINE;
    return 0;
}