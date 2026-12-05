#include <new.hh>

NOTHROW_T const NOTHROW = NOTHROW_T();

void *operator new(size_t size, NOTHROW_T const &) throw() {
    return tb_malloc(size);
}

void *operator new[](size_t size, NOTHROW_T const &) throw() {
    return tb_malloc(size);
}

void operator delete(void *ptr) throw() {
    tb_free(ptr);
}

void operator delete[](void *ptr) throw() {
    tb_free(ptr);
}

void operator delete(void *ptr, NOTHROW_T const &) throw() {
    tb_free(ptr);
}

void operator delete[](void *ptr, NOTHROW_T const &) throw() {
    tb_free(ptr);
}
