#include <new.hh>
#include <toolbox/heap.hh>

NOTHROW_T const NOTHROW = NOTHROW_T();

void *operator new(size_t size, NOTHROW_T const &) throw() {
    return tb::heap::malloc(size);
}

void *operator new[](size_t size, NOTHROW_T const &) throw() {
    return tb::heap::malloc(size);
}

void operator delete(void *ptr) throw() {
    tb::heap::free_alloc(ptr);
}

void operator delete[](void *ptr) throw() {
    tb::heap::free_alloc(ptr);
}

void operator delete(void *ptr, NOTHROW_T const &) throw() {
    tb::heap::free_alloc(ptr);
}

void operator delete[](void *ptr, NOTHROW_T const &) throw() {
    tb::heap::free_alloc(ptr);
}
