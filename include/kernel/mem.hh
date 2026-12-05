/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */

/** @file */
#ifndef YJKERNEL_KERNEL_MEM_H__
#define YJKERNEL_KERNEL_MEM_H__
#include <kernel/hal.hh>
#include <kernel/kernel.hh>
#include <vector.hh>
#include <toolbox.hh>

/* pmm ************************************************************************/

/** Describes a physical memory allocation. */
struct ALLOCATED_PAGE_INFO {
    PHYS_PTR base;   /**< Base physical address of the allocation. */
    long page_count; /**< Number of pages in the allocation. */

    /**
     * Describes a physical allocation.
     * @param base Base physical address.
     * @param page_count Number of allocated pages.
     */
    ALLOCATED_PAGE_INFO(PHYS_PTR base, long page_count) : base(base), page_count(page_count) {}
};

#ifdef YJKERNEL_SOURCE
/**
 * Adds a physical memory range to the page allocator.
 * @param base Page-aligned base address of the range.
 * @param page_count Number of pages in the range. It must be greater than zero.
 * @return RESULT_OK on success; otherwise, an error code.
 */
namespace krnl { namespace pmm {
RESULT register_mem(PHYS_PTR base, long page_count);
}}

/**
 * Allocates physical pages.
 * @param alloc_out Output parameter that receives the allocation details.
 *                  The value is undefined if the operation fails.
 * @param page_count Minimum number of pages to allocate. It must be greater than zero.
 * @return RESULT_OK on success; otherwise, an error code.
 *
 * @note The allocator may return more pages than requested.
 */
namespace krnl { namespace pmm {
RESULT malloc(ALLOCATED_PAGE_INFO *alloc_out, long page_count);
}}

/**
 * Returns physical pages to the page allocator.
 * @param alloc Allocation returned by krnl::pmm::malloc.
 */
namespace krnl { namespace pmm {
void free(ALLOCATED_PAGE_INFO const *alloc);
}}

/** @return Total size, in bytes, of physical memory registered with the allocator. */
namespace krnl { namespace pmm {
long get_total_mem_size(void);
}}

/** Displays physical memory pool information. */
namespace krnl { namespace pmm {
void show(void);
}}
#endif

/* vmm ************************************************************************/
/** Opaque virtual memory address space type. */
typedef struct vmm_addrspace VMM_ADDRSPACE;

/** Sentinel indicating that a VMM object does not specify physical memory. */
static const PHYS_PTR VMM_OBJECT_NO_PHYS = PHYS_PTR(0xffffffff);

/** Describes an allocated or mapped virtual memory region. */
struct VMM_OBJECT {
    PHYS_PTR phys_base;       /**< Physical base address, or VMM_OBJECT_NO_PHYS if pages are allocated on demand. */
    VMM_ADDRSPACE *addrspace; /**< Non-owning reference to the address space. */
    void *base;               /**< Base virtual address of the region. */
    long size;                /**< Size of the region in bytes. */
    VMM_MAP_FLAGS flags;      /**< Permissions and caching options for the region. */

    VMM_OBJECT()
        : phys_base(VMM_OBJECT_NO_PHYS), addrspace(NULL), base(NULL), size(0), flags(VMM_MAP_FLAG_NONE) {}
};

/**
 * Tracks pages in a virtual memory object that have not yet been mapped to physical memory.
 * A page is committed on its first valid access.
 */
typedef struct {
    VMM_OBJECT *object; /**< Non-owning reference to the virtual memory object. */
    TB_BITMAP bitmap;   /**< Bitmap with set bits for uncommitted pages. */
} UNCOMMITTED_OBJECT;

/**
 * Holds the virtual memory state for an address space.
 * The kernel uses one address space, and each user process has its own.
 */
struct vmm_addrspace {
    HAL_ADDRSPACE *hal_addrspace;                         /**< Hardware-specific address space state. */
    tb::VECTOR<VMM_OBJECT> avail_objects;               /**< List of available virtual memory ranges. */
    tb::VECTOR<VMM_OBJECT> allocated_objects;           /**< List of allocated virtual memory objects. */
    tb::VECTOR<UNCOMMITTED_OBJECT> uncommitted_objects; /**< List of objects with uncommitted pages. */
    bool is_user;                                         /**< Whether this address space is for user mode. */

    vmm_addrspace()
        : hal_addrspace(NULL), avail_objects(), allocated_objects(), uncommitted_objects(), is_user(false) {}
};

#ifdef YJKERNEL_SOURCE
/**
 * Creates an address space for a virtual memory range.
 * @param addrspace_out Output parameter that receives the new address space.
 *                      The value is undefined if the operation fails.
 * @param base Page-aligned base address of the range.
 * @param size Size of the range in bytes. It must be a multiple of the page size.
 * @param is_user Whether the address space is for user mode.
 * @return RESULT_OK on success; otherwise, an error code.
 */
namespace krnl { namespace vmm {
RESULT create_addrspace(VMM_ADDRSPACE **addrspace_out, void *base, long size, bool is_user);
}}

/**
 * Deletes an address space and its hardware-specific state.
 * @param addrspace Address space to delete. A NULL pointer is ignored.
 */

namespace krnl { namespace vmm {
void delete_addrspace(VMM_ADDRSPACE *addrspace);
}}
/**
 * Saves the current hardware page tables to an address space.
 * @param addrspace Address space that receives the current page tables.
 */
namespace krnl { namespace vmm {
void snapshot_current_to_addrspace(VMM_ADDRSPACE *addrspace);
}}

/**
 * Loads an address space's hardware page tables and flushes the TLB.
 * @param addrspace Address space whose page tables to load.
 */
namespace krnl { namespace vmm {
void load_from_addrspace(VMM_ADDRSPACE *addrspace);
}}

/** Returns the kernel address space, creating it on first use. */
namespace krnl { namespace vmm {
VMM_ADDRSPACE *kernel_addrspace(void);
}}
/** @return Current user address space, or NULL if none is active. */
namespace krnl { namespace vmm {
VMM_ADDRSPACE *current_user_addrspace(void);
}}

/**
 * Switches to a user address space and saves the previously active user address space.
 * @param addrspace User address space to activate.
 */
namespace krnl { namespace vmm {
void switch_to_user_addrspace(VMM_ADDRSPACE *addrspace);
}}

/**
 * Finds the address space associated with a virtual address.
 * @param ptr Virtual address to look up.
 * @return Address space associated with the address, or NULL if the address is not managed.
 */
namespace krnl { namespace vmm {
VMM_ADDRSPACE *addrspace_of(void *ptr);
}}

/**
 * Maps a physical memory range into the kernel address space.
 * @param phys_base Physical address of the range. It need not be page-aligned.
 * @param size Number of bytes to map. It must be greater than zero.
 * @return Pointer to the mapped range.
 *
 * @note This function asserts if the mapping fails.
 */
namespace krnl { namespace vmm {
void *ezmap(PHYS_PTR phys_base, long size);
}}

/**
 * Allocates a virtual memory object, using the specified physical pages as backing memory.
 * The object reserves a virtual range; pages are mapped on first access.
 * @param object_out Output parameter that receives the new object.
 *                   The value is undefined if the operation fails.
 * @param addrspace Address space in which to allocate the object.
 * @param phys_base Page-aligned base of the backing physical memory.
 *                  Use VMM_OBJECT_NO_PHYS to allocate physical pages on demand.
 * @param size Requested size in bytes. It must be greater than zero. The reserved range is rounded up to
 *             whole pages.
 * @param flags Permissions and caching options for the object.
 * @return RESULT_OK on success; otherwise, an error code.
 */
namespace krnl { namespace vmm {
RESULT alloc_object(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
}}

/**
 * Allocates a virtual memory object at a specified virtual address, using the specified physical pages.
 * The object reserves a virtual range; pages are mapped on first access.
 * @param object_out Output parameter that receives the new object.
 *                   The value is undefined if the operation fails.
 * @param addrspace Address space in which to allocate the object.
 * @param virt_base Page-aligned base address for the object.
 * @param phys_base Page-aligned base of the backing physical memory.
 *                  Use VMM_OBJECT_NO_PHYS to allocate physical pages on demand.
 * @param size Requested size in bytes. It must be greater than zero. The reserved range is rounded up to
 *             whole pages.
 * @param flags Permissions and caching options for the object.
 * @return RESULT_OK on success; otherwise, an error code.
 */
namespace krnl { namespace vmm {
RESULT alloc_object_at(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
}}

/**
 * Frees a virtual memory object and returns its virtual range to the address space.
 * @param object Object to free. A NULL pointer is ignored.
 */
namespace krnl { namespace vmm {
void free(VMM_OBJECT *object);
}}

/**
 * Allocates virtual memory backed by physical pages allocated on demand.
 * @param object_out Output parameter that receives the new object.
 *                   The value is undefined if the operation fails.
 * @param addrspace Address space in which to allocate the object.
 * @param virt_base Page-aligned base address for the object.
 * @param size Requested size in bytes. It must be greater than zero. The reserved range is rounded up to
 *             whole pages.
 * @param flags Permissions and caching options for the object.
 * @return RESULT_OK on success; otherwise, an error code.
 */
namespace krnl { namespace vmm {
RESULT alloc_at(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, void *virt_base, long size, VMM_MAP_FLAGS flags);
}}

/**
 * Allocates virtual memory backed by physical pages allocated on demand.
 * @param object_out Output parameter that receives the new object.
 *                   The value is undefined if the operation fails.
 * @param addrspace Address space in which to allocate the object.
 * @param size Requested size in bytes. It must be greater than zero. The reserved range is rounded up to
 *             whole pages.
 * @param flags Permissions and caching options for the object.
 * @return RESULT_OK on success; otherwise, an error code.
 */
namespace krnl { namespace vmm {
RESULT alloc(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, long size, VMM_MAP_FLAGS flags);
}}

/**
 * Maps physical memory into an address space. Pages are mapped on first access.
 * @param object_out Output parameter that receives the new object.
 *                   The value is undefined if the operation fails.
 * @param addrspace Address space in which to map the memory.
 * @param phys_base Page-aligned base address of the physical memory.
 * @param size Requested size in bytes. It must be greater than zero. The mapped range is rounded up to
 *             whole pages.
 * @param flags Permissions and caching options for the mapping.
 * @return RESULT_OK on success; otherwise, an error code.
 */
namespace krnl { namespace vmm {
RESULT map(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
}}

/**
 * Maps physical memory at a specified virtual address. Pages are mapped on first access.
 * @param object_out Output parameter that receives the new object.
 *                   The value is undefined if the operation fails.
 * @param addrspace Address space in which to map the memory.
 * @param virt_base Page-aligned base address for the mapping.
 * @param phys_base Page-aligned base address of the physical memory.
 * @param size Requested size in bytes. It must be greater than zero. The mapped range is rounded up to
 *             whole pages.
 * @param flags Permissions and caching options for the mapping.
 * @return RESULT_OK on success; otherwise, an error code.
 */
namespace krnl { namespace vmm {
RESULT map_at(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
}}

/**
 * Maps a physical memory range that may start at an unaligned address.
 * @param object_out Output parameter that receives the mapped object.
 *                   The value is undefined if the operation fails.
 * @param addrspace Address space in which to map the memory.
 * @param phys_base Physical address of the range, which need not be page-aligned.
 * @param size Number of bytes to map. It must be greater than zero.
 * @param flags Permissions and caching options for the mapping.
 * @return Pointer corresponding to `phys_base`, or NULL if the mapping fails.
 */
namespace krnl { namespace vmm {
void *map_unaligned(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
}}

/**
 * Maps an unaligned physical memory range at a specified virtual address.
 * @param object_out Output parameter that receives the mapped object.
 *                   The value is undefined if the operation fails.
 * @param addrspace Address space in which to map the memory.
 * @param virt_base Page-aligned base address for the mapping.
 * @param phys_base Physical address of the range, which need not be page-aligned.
 * @param size Number of bytes to map. It must be greater than zero.
 * @param flags Permissions and caching options for the mapping.
 * @return Pointer corresponding to `phys_base`, or NULL if the mapping fails.
 */
namespace krnl { namespace vmm {
void *map_unaligned_at(VMM_OBJECT **object_out, VMM_ADDRSPACE *addrspace, void *virt_base, PHYS_PTR phys_base, long size, VMM_MAP_FLAGS flags);
}}

/**
 * Handles a virtual memory page fault.
 * Valid faults on uncommitted pages are handled by mapping a physical page.
 * Invalid faults cause a system krnl::system::panic.
 * @param ptr Faulting virtual address.
 * @param was_present Whether the fault was caused by a present-page protection violation.
 * @param was_write Whether the faulting access was a write.
 * @param was_user Whether the fault occurred in user mode.
 * @param frame Trap frame for the fault.
 */
namespace krnl { namespace vmm {
void page_fault(void *ptr, bool was_present, bool was_write, bool was_user, HAL_TRAP_FRAME *frame);
}}

/** Displays virtual memory information. */
namespace krnl { namespace vmm {
void show(void);
}}

#endif

#endif
