/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
#ifndef INCLUDE_KERNEL_MEM_VMM_HH__
#define INCLUDE_KERNEL_MEM_VMM_HH__
#include <kernel/hal.hh>
#include <kernel/mem/vmmflag.hh>
#include <kernel/phys.hh>
#include <kernel/result.hh>
#include <stdbool.h>
#include <stddef.h>
#include <toolbox/bitmap.hh>
#include <vector.hh>

namespace krnl {

/** Opaque virtual memory address space type. */
struct VMM_ADDRSPACE;

/** Sentinel indicating that a VMM object does not specify physical memory. */
static const krnl::PHYS_PTR VMM_OBJECT_NO_PHYS = krnl::PHYS_PTR(0xffffffff);

/** Describes an allocated or mapped virtual memory region. */
struct VMM_OBJECT {
    krnl::PHYS_PTR phys_base;       /**< Physical base address, or VMM_OBJECT_NO_PHYS if pages are allocated on demand. */
    krnl::VMM_ADDRSPACE *addrspace; /**< Non-owning reference to the address space. */
    void *base;                     /**< Base virtual address of the region. */
    long size;                      /**< Size of the region in bytes. */
    krnl::VMM_MAP_FLAGS flags;      /**< Permissions and caching options for the region. */

    VMM_OBJECT()
        : phys_base(VMM_OBJECT_NO_PHYS), addrspace(NULL), base(NULL), size(0), flags(krnl::VMM_MAP_FLAG_NONE) {}

    /**
     * Creates a virtual memory region with the specified attributes.
     * @param phys_base Physical backing address, or VMM_OBJECT_NO_PHYS for on-demand allocation.
     * @param addrspace Address space that contains this region.
     * @param base Base virtual address of the region.
     * @param size Size of the region in bytes.
     * @param flags Mapping permissions and options.
     */
    VMM_OBJECT(krnl::PHYS_PTR phys_base, krnl::VMM_ADDRSPACE &addrspace, void *base, long size, krnl::VMM_MAP_FLAGS flags)
        : phys_base(phys_base), addrspace(&addrspace), base(base), size(size), flags(flags) {}

    /**
     * Removes `size` bytes from the beginning of this region.
     * @param size Number of bytes to remove.
     * @return krnl::RESULT_OK on success; otherwise, an error code.
     */
    krnl::RESULT shrink_at_start(long size);

    /**
     * Sets the inclusive end address of this region.
     * @param ptr New inclusive end address.
     * @return krnl::RESULT_OK on success; otherwise, an error code.
     */
    krnl::RESULT set_end(void *ptr);

    /**
     * Unmaps this object, returns its virtual range to its address space, and destroys it.
     * @note This object must not be used after this call.
     */
    void release(void);
};

/**
 * Tracks pages in a virtual memory object that have not yet been mapped to physical memory.
 * A page is committed on its first valid access.
 */
struct UNCOMMITTED_OBJECT {
    VMM_OBJECT *object; /**< Non-owning reference to the virtual memory object. */
    tb::BITMAP bitmap;  /**< Bitmap with set bits for uncommitted pages. */

    /**
     * Checks whether a page has not yet been committed.
     * @param page_index Page index to examine.
     * @return true if the page has not yet been committed.
     */
    bool is_page_uncommitted(long page_index) const;

    /**
     * Marks `page_index` as committed.
     * @param page_index Page index to mark.
     */
    void mark_page_committed(long page_index);

    /** @return true if any pages remain uncommitted. */
    bool has_uncommitted_pages(void) const;

    /** @return Number of uncommitted pages in the associated object. */
    long uncommitted_count(void) const;
};

/**
 * Holds the virtual memory state for an address space.
 * The kernel uses one address space, and each user process has its own.
 */
struct VMM_ADDRSPACE {
    krnl::hal::ADDRSPACE *hal_addrspace;                /**< Hardware-specific address space state. */
    tb::VECTOR<VMM_OBJECT> avail_objects;               /**< List of available virtual memory ranges. */
    tb::VECTOR<VMM_OBJECT *> allocated_objects;         /**< List of allocated virtual memory objects. */
    tb::VECTOR<UNCOMMITTED_OBJECT> uncommitted_objects; /**< List of objects with uncommitted pages. */
    bool is_user;                                       /**< Whether this address space is for user mode. */

    VMM_ADDRSPACE()
        : hal_addrspace(NULL), avail_objects(), allocated_objects(), uncommitted_objects(), is_user(false) {}

    /**
     * Creates an address space for a virtual memory range.
     * @param addrspace_out Output parameter that receives the new address space.
     *                      The value is undefined if the operation fails.
     * @param base Page-aligned base address of the range.
     * @param size Size of the range in bytes. It must be a multiple of the page size.
     * @param is_user Whether this address space is for user mode.
     * @return krnl::RESULT_OK on success; otherwise, an error code.
     */
    static krnl::RESULT create(krnl::VMM_ADDRSPACE **addrspace_out, void *base, long size, bool is_user);

    /** Releases allocated regions and the hardware-specific address space. */
    ~VMM_ADDRSPACE();

    /** Saves the current hardware page tables to this address space. */
    void snapshot_current(void);

    /** Loads this address space's hardware page tables and flushes the TLB. */
    void load(void);

    /**
     * Adds an available virtual memory region in address order.
     * @param object Region to add.
     * @return krnl::RESULT_OK on success; otherwise, an error code.
     */
    krnl::RESULT add_avail_object(krnl::VMM_OBJECT &object);

    /**
     * Removes an available region and returns an allocated copy of it.
     * @param object_out Receives the copy on success.
     * @param object Available region to remove.
     * @return krnl::RESULT_OK on success; otherwise, an error code.
     */
    krnl::RESULT take_avail_object(krnl::VMM_OBJECT **object_out, krnl::VMM_OBJECT &object);

    /**
     * Finds and removes an available region with at least the requested page count.
     * @param object_out Receives the selected region on success.
     * @param page_count Minimum number of pages required.
     * @return krnl::RESULT_OK on success; otherwise, an error code.
     */
    krnl::RESULT take_avail_object_with_min_size(krnl::VMM_OBJECT **object_out, long page_count);

    /**
     * Finds and removes an available region containing the requested address range.
     * @param object_out Receives the selected region on success.
     * @param start_addr Inclusive start address.
     * @param end_addr Inclusive end address.
     * @return krnl::RESULT_OK on success; otherwise, an error code.
     */
    krnl::RESULT take_avail_object_including(krnl::VMM_OBJECT **object_out, uintptr_t start_addr, uintptr_t end_addr);

    /**
     * Removes the available region whose base matches `base`.
     * @param base Base address to find.
     */
    void remove_avail_object_at(void *base);

    /**
     * Finds the uncommitted allocation containing `addr`.
     * @param addr Address to search for.
     * @return The containing allocation, or NULL if none exists.
     */
    krnl::UNCOMMITTED_OBJECT *find_object_in_uncommitted(uintptr_t addr);

    /**
     * Allocates a virtual memory object backed by the specified physical pages.
     * Pages are mapped on first access.
     * @param object_out Output parameter that receives the new object.
     *                   The value is undefined if the operation fails.
     * @param phys_base Page-aligned backing address, or VMM_OBJECT_NO_PHYS for on-demand pages.
     * @param size Requested size in bytes. It must be greater than zero.
     * @param flags Permissions and caching options for the object.
     * @return krnl::RESULT_OK on success; otherwise, an error code.
     */
    krnl::RESULT alloc_object(VMM_OBJECT **object_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);

    /**
     * Allocates a virtual memory object at a specified virtual address.
     * Pages are mapped on first access.
     * @param object_out Output parameter that receives the new object.
     *                   The value is undefined if the operation fails.
     * @param virt_base Page-aligned base address for the object.
     * @param phys_base Page-aligned backing address, or VMM_OBJECT_NO_PHYS for on-demand pages.
     * @param size Requested size in bytes. It must be greater than zero.
     * @param flags Permissions and caching options for the object.
     * @return krnl::RESULT_OK on success; otherwise, an error code.
     */
    krnl::RESULT alloc_object_at(VMM_OBJECT **object_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);

    /**
     * Allocates virtual memory backed by physical pages allocated on demand.
     * @param object_out Receives the new object. Its value is undefined on failure.
     * @param size Requested size in bytes; it must be greater than zero.
     * @param flags Permissions and caching options for the object.
     * @return krnl::RESULT_OK on success; otherwise, an error code.
     */
    krnl::RESULT alloc(VMM_OBJECT **object_out, long size, krnl::VMM_MAP_FLAGS flags);
    /**
     * Allocates virtual memory at a specified address, backed by on-demand pages.
     * @param object_out Receives the new object. Its value is undefined on failure.
     * @param virt_base Page-aligned base address for the object.
     * @param size Requested size in bytes; it must be greater than zero.
     * @param flags Permissions and caching options for the object.
     * @return krnl::RESULT_OK on success; otherwise, an error code.
     */
    krnl::RESULT alloc_at(VMM_OBJECT **object_out, void *virt_base, long size, krnl::VMM_MAP_FLAGS flags);
    /**
     * Maps physical memory into this address space.
     * @param object_out Receives the new object. Its value is undefined on failure.
     * @param phys_base Page-aligned physical address to map.
     * @param size Requested size in bytes; it must be greater than zero.
     * @param flags Permissions and caching options for the mapping.
     * @return krnl::RESULT_OK on success; otherwise, an error code.
     */
    krnl::RESULT map(VMM_OBJECT **object_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);
    /**
     * Maps physical memory at a specified address in this address space.
     * @param object_out Receives the new object. Its value is undefined on failure.
     * @param virt_base Page-aligned base address for the mapping.
     * @param phys_base Page-aligned physical address to map.
     * @param size Requested size in bytes; it must be greater than zero.
     * @param flags Permissions and caching options for the mapping.
     * @return krnl::RESULT_OK on success; otherwise, an error code.
     */
    krnl::RESULT map_at(VMM_OBJECT **object_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);

    /**
     * Maps a physical memory range that may start at an unaligned address.
     * @param object_out Receives the mapped object. Its value is undefined on failure.
     * @param phys_base Physical address of the range, which need not be page-aligned.
     * @param size Number of bytes to map; it must be greater than zero.
     * @param flags Permissions and caching options for the mapping.
     * @return Pointer corresponding to `phys_base`, or NULL if mapping fails.
     */
    void *map_unaligned(VMM_OBJECT **object_out, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);
    /**
     * Maps an unaligned physical range at a specified virtual address.
     * @param object_out Receives the mapped object. Its value is undefined on failure.
     * @param virt_base Page-aligned base address for the mapping.
     * @param phys_base Physical address of the range, which need not be page-aligned.
     * @param size Number of bytes to map; it must be greater than zero.
     * @param flags Permissions and caching options for the mapping.
     * @return Pointer corresponding to `phys_base`, or NULL if mapping fails.
     */
    void *map_unaligned_at(VMM_OBJECT **object_out, void *virt_base, krnl::PHYS_PTR phys_base, long size, krnl::VMM_MAP_FLAGS flags);
};

#ifdef YJKERNEL_SOURCE

namespace vmm {

/** Returns the kernel address space, creating it on first use. */
krnl::VMM_ADDRSPACE *kernel_addrspace(void);
/** @return Current user address space, or NULL if none is active. */
krnl::VMM_ADDRSPACE *current_user_addrspace(void);

/**
 * Switches to a user address space and saves the previously active user address space.
 * @param addrspace User address space to activate.
 */
void switch_to_user_addrspace(krnl::VMM_ADDRSPACE &addrspace);

/**
 * Finds the address space associated with a virtual address.
 * @param ptr Virtual address to look up.
 * @return Address space associated with the address, or NULL if the address is not managed.
 */
krnl::VMM_ADDRSPACE *addrspace_of(void *ptr);

/**
 * Maps a physical memory range into the kernel address space.
 * @param phys_base Physical address of the range. It need not be page-aligned.
 * @param size Number of bytes to map. It must be greater than zero.
 * @return Pointer to the mapped range.
 *
 * @note This function asserts if the mapping fails.
 */
void *ezmap(krnl::PHYS_PTR phys_base, long size);

/**
 * Handles a virtual memory page fault.
 * Valid faults on uncommitted pages are handled by mapping a physical page.
 * Invalid faults cause a system krnl::panic.
 * @param ptr Faulting virtual address.
 * @param was_present Whether the fault was caused by a present-page protection violation.
 * @param was_write Whether the faulting access was a write.
 * @param was_user Whether the fault occurred in user mode.
 * @param frame Trap frame for the fault.
 */
void page_fault(void *ptr, bool was_present, bool was_write, bool was_user, krnl::hal::TRAP_FRAME &frame);

/** Displays virtual memory information. */
void show(void);

} // namespace vmm
#endif

} // namespace krnl
#endif
