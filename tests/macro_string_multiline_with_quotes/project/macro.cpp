#include <iostream>
#include <string>

#define MULTILINE_STRING \
    std::string s = "This is a string with a newline\n\
    and an escaped quote: \" inside it\n \
    and it continues here"; \
    std::cout << s << std::endl;

int main() {
    MULTILINE_STRING;
    return 0;
}
