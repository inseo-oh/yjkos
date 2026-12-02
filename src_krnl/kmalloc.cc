#include <kernel/hal.hh>
#include <kernel/kernel.hh>
#include <kernel/mem.hh>
#include <stddef.h>
#include <stdint.h>
#include <toolbox.hh>

static TB_HEAP s_heap;

static uint8_t s_initial_heap[1024 * 1024 * 2];
static bool s_initialized = false;
static void init(void) {
    enter_critical_section();
    tb_assert(!s_initialized);
    s_heap.page_size = hal_mmu_page_size;
    s_heap.block_size = 64;
    tb_heap_add_mem(&s_heap, s_initial_heap, sizeof(s_initial_heap));
    s_initialized = true;
    leave_critical_section();
}

void *kmalloc(long size) {
    enter_critical_section();
    if (!s_initialized) {
        init();
    }
    void *res = tb_heap_alloc(&s_heap, size);
    leave_critical_section();
    return res;
}
void kfree(void *ptr) {
    enter_critical_section();
    tb_heap_free(&s_heap, ptr);
    leave_critical_section();
}
void *krealloc(void *ptr, long new_size) {
    enter_critical_section();
    if (!s_initialized) {
        init();
    }
    void *res = tb_heap_realloc(&s_heap, ptr, new_size);
    leave_critical_section();
    return res;
}
void *kcalloc(long size, long elements) {
    if ((SIZE_MAX / size) < (size_t)elements) {
        return NULL;
    }
    return kmalloc(size * elements);
}
void *krealloc_array(void *ptr, long new_size, long new_elems) {
    if ((SIZE_MAX / new_size) < (size_t)new_elems) {
        return NULL;
    }
    return krealloc(ptr, new_size * new_elems);
}
RESULT kmalloc_expand_heap(void) {
    enter_critical_section();
    long tb_heap_size = pmm_get_total_mem_size(); /* TODO: Limit to certain size */
    tb_printf("Expanding kernel heap by %ld bytes...\n", tb_heap_size);
    VMM_OBJECT *object;
    RESULT res = vmm_alloc(&object, vmm_kernel_addrspace(), tb_heap_size, VMM_MAP_FLAG_WRITE);
    if (res != RESULT_OK) {
        tb_printf("Kernel heap VMM reservation failed: %08lX\n", (unsigned long)res);
        leave_critical_section();
        return res;
    }
    tb_printf("Kernel heap VMM reservation complete at %p. Initializing heap...\n", object->base);
    tb_heap_add_mem(&s_heap, object->base, tb_heap_size);
    tb_printf("Kernel heap initialization complete.\n");
    leave_critical_section();
    return RESULT_OK;
}
void kmalloc_show(void) {
    tb_printf("# Kmalloc heap status\n");
    tb_printf("\n");
    tb_printf("Page size       : %ld bytes\n", s_heap.page_size);
    tb_printf("Heap block size : %ld bytes\n", s_heap.block_size);
    tb_printf("Free block count: %ld blocks (%ldK)\n", s_heap.free_block_count, (s_heap.free_block_count * s_heap.block_size) / 1024);
}
