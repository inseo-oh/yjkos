#include <kernel/hal.hh>
#include <kernel/kernel.hh>
#include <kernel/mem.hh>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox.hh>

static TB_HEAP s_heap;

static uint8_t s_initial_heap[1024 * 1024 * 2];
static bool s_initialized = false;
NOTHROW_T const NOTHROW = NOTHROW_T();

static void init(void) {
    enter_critical_section();
    tb_assert(!s_initialized);
    s_heap.page_size = hal_mmu_page_size;
    s_heap.block_size = 64;
    tb_heap_add_mem(&s_heap, s_initial_heap, sizeof(s_initial_heap));
    s_initialized = true;
    leave_critical_section();
}

extern "C" void *tb_malloc(size_t size) {
    if (size > (size_t)LONG_MAX) {
        return NULL;
    }
    if (size == 0) {
        size = 1;
    }
    enter_critical_section();
    if (!s_initialized) {
        init();
    }
    void *res = tb_heap_alloc(&s_heap, (long)size);
    leave_critical_section();
    return res;
}

extern "C" void tb_free(void *ptr) {
    if (ptr == NULL) {
        return;
    }
    enter_critical_section();
    tb_heap_free(&s_heap, ptr);
    leave_critical_section();
}

RESULT kernel_heap_expand(void) {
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
void kernel_heap_show(void) {
    tb_printf("# Kernel heap status\n");
    tb_printf("\n");
    tb_printf("Page size       : %ld bytes\n", s_heap.page_size);
    tb_printf("Heap block size : %ld bytes\n", s_heap.block_size);
    tb_printf("Free block count: %ld blocks (%ldK)\n", s_heap.free_block_count, (s_heap.free_block_count * s_heap.block_size) / 1024);
}
