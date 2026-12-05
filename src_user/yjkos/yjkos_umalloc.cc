#include <kernel/kernel.hh>
#include <kernel/mem.hh>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox.hh>
#include <userspace/new.hh>
#include <userspace/yjkos.hh>

static TB_HEAP s_heap;
static bool s_initialized = false;
NOTHROW_T const NOTHROW = NOTHROW_T();

static void init(void) {
    tb_assert(!s_initialized);
    s_heap.page_size = u_page_size();
    s_heap.block_size = 64;
    long tb_heap_size = 1024 * 1024 * 4; /* TODO: Get from kernel */
    void *alloc;
    RESULT res = u_vmm_alloc(&alloc, tb_heap_size, VMM_MAP_FLAG_WRITE);
    tb_assert(res == RESULT_OK);
    tb_heap_add_mem(&s_heap, alloc, tb_heap_size);
    s_initialized = true;
}

static void *do_alloc(size_t size) {
    if (size > (size_t)LONG_MAX) {
        return NULL;
    }
    if (!s_initialized) {
        init();
    }
    return tb_heap_alloc(&s_heap, (long)size);
}

static void do_free(void *ptr) {
    if (ptr != NULL) {
        tb_heap_free(&s_heap, ptr);
    }
}

void *operator new(size_t size, NOTHROW_T const &) throw() {
    return do_alloc(size);
}

void *operator new[](size_t size, NOTHROW_T const &) throw() {
    return do_alloc(size);
}

void operator delete(void *ptr) throw() {
    do_free(ptr);
}

void operator delete[](void *ptr) throw() {
    do_free(ptr);
}

void operator delete(void *ptr, NOTHROW_T const &) throw() {
    do_free(ptr);
}

void operator delete[](void *ptr, NOTHROW_T const &) throw() {
    do_free(ptr);
}
