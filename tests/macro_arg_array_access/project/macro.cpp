#include <iostream>
#define SQUARE(x) \
	((x) * (x)); \
        std::cout << "hi";

int main() {
    int arr[] = {1, 2, 3, 1500, 5};
    int idx = 2;
    SQUARE(arr[idx + 1]); // SQUARE(4)
    return 0;
}

