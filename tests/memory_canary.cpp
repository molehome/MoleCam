// Writes one byte past the end of its memory, on purpose. If the checker says nothing about this, it is not checking anything.
#include <cstdio>
#include <vector>

int main(int argc, char**) {
    std::vector<char> room(16);
    volatile char* p = room.data();
    p[15 + argc] = 1;
    std::printf("Nobody noticed\n");
    return 0;
}
