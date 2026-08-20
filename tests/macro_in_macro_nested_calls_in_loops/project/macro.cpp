#include <iostream>

#define PRINT_SUM(a,b) \
    do { \
        int s = (a) + (b); \
        std::cout << "[PRINT_SUM] " << s << std::endl; \
        int d = s * 2; \
        std::cout << "[PRINT_SUM] Double = " << d << std::endl; \
    } while(0)

#define LOOP_AND_SUM(arr, n) \
    do { \
        for (int i = 0; i < (n); ++i) { \
            arr[i] = i; \
            PRINT_SUM(i, n); \
        } \
        std::cout << "[LOOP_AND_SUM] Finished loop of size " << (n) << std::endl; \
    } while(0)

int main() {
    const int n = 3;
    int arr[n]; // fixed-size array
    LOOP_AND_SUM(arr, n);

    // Optional: print array contents
    std::cout << "Array contents: ";
    for (int i = 0; i < n; ++i)
        std::cout << arr[i] << " ";
    std::cout << std::endl;

    return 0;
}
