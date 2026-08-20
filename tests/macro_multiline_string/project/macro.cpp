#include <iostream>
#include <string>

#define MULTILINE_STRING \
    std::string s = "\n\
Display values are in units of the first available SIZE from --block-size,\n\
and the %s_BLOCK_SIZE, BLOCK_SIZE and BLOCKSIZE environment variables.\n\
Otherwise, units default to 1024 bytes (or 512 if POSIXLY_CORRECT is set).\n\
"; \
    std::cout << s << std::endl;

int main() {
    MULTILINE_STRING;
    return 0;
}

