#include <kernel/hal.h>
#include <kernel/heap.h>
#include <kernel/mem/pmm.h>
#include <kernel/mem/vmm.h>
#include <kernel/msg.h>
#include <kernel/result.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>
#include <toolbox/heap.h>

static MSG msg = {.prefix_ = "heap"};
static HEAP s_heap;
static uint8_t s_initial_heap[8 * 1024];
static bool s_initialized = false;

static void init(void) {
    enter_critical_section();
    assert(!s_initialized);
    s_heap.page_size = hal_mmu_page_size;
    s_heap.block_size = 64;
    heap_add_region(&s_heap, s_initial_heap, sizeof(s_initial_heap));
    s_initialized = true;
    leave_critical_section();
}

void *heap_malloc(size_t size) {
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
    void *res = heap_alloc(&s_heap, (long)size);
    leave_critical_section();
    return res;
}

void heap_free(void *ptr) {
    if (ptr == NULL) {
        return;
    }
    enter_critical_section();
    heap_free_mem(&s_heap, ptr);
    leave_critical_section();
}

RESULT heap_expand(void) {
    enter_critical_section();
    uintptr_t kernel_vm_start = (uintptr_t)hal_mmu_kernel_vm_start();
    uintptr_t kernel_vm_end = (uintptr_t)hal_mmu_kernel_vm_end();
    long max_heap_size = kernel_vm_end - kernel_vm_start + 1;
    long heap_size = pmm_get_total_phys_mem_bytes();
    if (max_heap_size < heap_size) {
        heap_size = max_heap_size;
    }
    VMM_OBJ *obj;
    RESULT res = vmm_addrspace_alloc(vmm_kernel_addrspace(), &obj, heap_size, VMM_MAP_FLAG_WRITE);
    if (res != RESULT_OK) {
        msg("Kernel heap VMM reservation failed: (Error %lX: %s)", (unsigned long)res, strerror(res));
        leave_critical_section();
        return res;
    }
    heap_add_region(&s_heap, obj->virt_base, heap_size);
    leave_critical_section();
    return RESULT_OK;
}
void heap_show(void) {
    printf("# Kernel heap status\n");
    printf("\n");
    printf("Page size       : %ld bytes\n", s_heap.page_size);
    printf("Heap block size : %ld bytes\n", s_heap.block_size);
    printf("Free block count: %ld blocks (%ldK)\n", s_heap.free_block_count, (s_heap.free_block_count * s_heap.block_size) / 1024);
}
