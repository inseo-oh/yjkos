#include <kernel/kernel.hh>
#include <kernel/mem.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox.hh>
#include <userspace/yjkos.hh>

static TB_HEAP s_heap;

static bool s_initialized = false;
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

void *umalloc(long size) {
    if (!s_initialized) {
        init();
    }
    void *res = tb_heap_alloc(&s_heap, size);
    return res;
}
void ufree(void *ptr) {
    tb_heap_free(&s_heap, ptr);
}
void *urealloc(void *ptr, long new_size) {
    if (!s_initialized) {
        init();
    }
    void *res = tb_heap_realloc(&s_heap, ptr, new_size);
    return res;
}
void *ucalloc(long size, long elements) {
    if ((SIZE_MAX / size) < (size_t)elements) {
        return NULL;
    }
    return umalloc(size * elements);
}
void *urealloc_array(void *ptr, long new_size, long new_elems) {
    if ((SIZE_MAX / new_size) < (size_t)new_elems) {
        return NULL;
    }
    return urealloc(ptr, new_size * new_elems);
}
