#include <iostream>

#define CALL_OP(op, num) op##num()  // Concatenate 'op' + number, then call

void op1() { std::cout << "Operation 1 executed\n"; }
void op2() { std::cout << "Operation 2 executed\n"; }
void op3() { std::cout << "Operation 3 executed\n"; }

int main() {
    CALL_OP(op, 1);  // Expands to op1()
    CALL_OP(op, 2);  // Expands to op2()
    CALL_OP(op, 3);  // Expands to op3()
}
