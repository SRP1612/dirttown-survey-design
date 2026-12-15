#include "../src/colour_locks.h"
#include <cstdio>
int main() {
    for (unsigned mask = 0; mask < 256; ++mask)
        if (colour_locks::Parse(colour_locks::Serialize(mask)) != mask) return 1;
    if (colour_locks::Parse("locks-v1\r\n0\r\n7\n8\n-1\n2junk\nunknown\n") != 129) return 1;
    if (colour_locks::Parse("locks-v2\n1\n") != 0) return 1;
    std::puts("colour locks: all passed");
    return 0;
}
