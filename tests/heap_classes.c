#include "bl_heap_classes.h"
#include <assert.h>
#include <stdio.h>
static unsigned reference(uint32_t size) {
    uint64_t need=(uint64_t)size+HDR;
    unsigned c=4*MIN_SHIFT;
    while(c<NCLASSES&&(class_len(c)<need||class_len(c)%16)) ++c;
    return c;
}
int main(void) {
    for (uint32_t i=0;i<100000;++i) assert(size_class(i)==reference(i));
    for (unsigned c=4*MIN_SHIFT;c<NCLASSES;++c) {
        uint32_t n=(uint32_t)class_len(c)-HDR;
        assert(size_class(n)==reference(n));
        if(n) assert(size_class(n-1)==reference(n-1));
        assert(size_class(n+1)==reference(n+1));
    }
    assert(size_class(UINT32_MAX)==NCLASSES);
    puts("guest size class indexing: OK");
}
