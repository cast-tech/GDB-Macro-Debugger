#include <iostream>
#include <ctime>   // old-school timing, universally supported

#define TIMED_CALL(prefix, id, arg)                                           \
    do {                                                                      \
        std::clock_t start = std::clock();                                    \
        std::cout << "Running " #prefix #id " with argument: " << arg << '\n';\
        prefix##id(arg);                                                      \
        std::clock_t end = std::clock();                                      \
        double seconds = double(end - start) / CLOCKS_PER_SEC;                \
        std::cout << #prefix #id " completed in " << seconds << " s\n\n";     \
    } while (0)

void job1(int x) { for (int i = 0; i < x; ++i); }
void job2(int x) { for (int i = 0; i < x * 2; ++i); }

int main() {
    TIMED_CALL(job, 1, 1000000);
    TIMED_CALL(job, 2, 2000000);
}

