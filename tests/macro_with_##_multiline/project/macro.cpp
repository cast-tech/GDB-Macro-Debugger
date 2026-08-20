#include <iostream>

#define CALL_FUNCTION(prefix, id) \
    do {                          \
        std::cout << "Calling " #prefix #id "...\n"; \
        prefix##id();             \
        std::cout << "Finished " #prefix #id "\n\n"; \
    } while (0)

void task1() { std::cout << "Executing Task 1 logic\n"; }
void task2() { std::cout << "Executing Task 2 logic\n"; }
void task3() { std::cout << "Executing Task 3 logic\n"; }

int main() {
    CALL_FUNCTION(task, 1);  // expands into a multi-line call block
    CALL_FUNCTION(task, 2);
    CALL_FUNCTION(task, 3);
}
