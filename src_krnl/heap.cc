#include <kernel/hal.hh>
#include <kernel/heap.hh>
#include <kernel/mem/pmm.hh>
#include <kernel/mem/vmm.hh>
#include <kernel/msg.hh>
#include <kernel/result.hh>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.hh>
#include <toolbox/base.hh>
#include <toolbox/heap.hh>

static krnl::MSG msg("heap");
static tb::HEAP s_heap;
static uint8_t s_initial_heap[16 * 1024];
static bool s_initialized = false;

static void init(void) {
    enter_critical_section();
    tb_assert(!s_initialized);
    s_heap.page_size = krnl::hal::mmu_page_size;
    s_heap.block_size = 64;
    tb::heap::add_mem(&s_heap, s_initial_heap, sizeof(s_initial_heap));
    s_initialized = true;
    leave_critical_section();
}

void *tb::heap::malloc(size_t size) {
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
    void *res = tb::heap::alloc(&s_heap, (long)size);
    leave_critical_section();
    return res;
}

void tb::heap::free_alloc(void *ptr) {
    if (ptr == NULL) {
        return;
    }
    enter_critical_section();
    tb::heap::free(&s_heap, ptr);
    leave_critical_section();
}

krnl::RESULT krnl::heap_expand(void) {
    enter_critical_section();
    uintptr_t kernel_vm_start = (uintptr_t)krnl::hal::mmu_kernel_vm_start();
    uintptr_t kernel_vm_end = (uintptr_t)krnl::hal::mmu_kernel_vm_end();
    long max_heap_size = kernel_vm_end - kernel_vm_start + 1;
    long tb_heap_size = krnl::pmm::get_total_mem_size();
    if (max_heap_size < tb_heap_size) {
        tb_heap_size = max_heap_size;
    }
    krnl::VMM_OBJECT *object;
    krnl::RESULT res = krnl::vmm::alloc(&object, krnl::vmm::kernel_addrspace(), tb_heap_size, krnl::VMM_MAP_FLAG_WRITE);
    if (res != krnl::RESULT_OK) {
        msg("Kernel heap VMM reservation failed: %08lX\n", (unsigned long)res);
        leave_critical_section();
        return res;
    }
    tb::heap::add_mem(&s_heap, object->base, tb_heap_size);
    leave_critical_section();
    return krnl::RESULT_OK;
}
void krnl::heap_show(void) {
    tb_printf("# Kernel heap status\n");
    tb_printf("\n");
    tb_printf("Page size       : %ld bytes\n", s_heap.page_size);
    tb_printf("Heap block size : %ld bytes\n", s_heap.block_size);
    tb_printf("Free block count: %ld blocks (%ldK)\n", s_heap.free_block_count, (s_heap.free_block_count * s_heap.block_size) / 1024);
}
