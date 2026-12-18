// Copyright (c) 2026, Oh Inseo
// SPDX-License-Identifier: BSD-2-Clause
// See LICENSE for details.
#include <kernel/hal.h>
#include <kernel/mem/pmm.h>
#include <kernel/phys.h>
#include <kernel/result.h>
#include <toolbox/heap.h>
#include <toolbox/heap.h>
#include <stddef.h>
#include <stdint.h>
#include <toolbox/assert.h>
#include <toolbox/base.h>
#include <toolbox/bitmap.h>
#include <vector.h>

// Physical memory management is done using buddy allocation algorithm.
// There are several levels in metadata area, and each level corresponds to
// specific allocation size, which is also size of the block.
//
// If there are N pages:
// -    Level 0: Each block consists of N   pages, and the level has 1 page.
// -    Level 1: Each block consists of N/2 pages, and the level has 2 pages.
// -    Level 2: Each block consists of N/4 pages, and the level has 4 pages.
// - ...
// - Last level: Each block consists of 1   page,  and the level has N pages.
//
// Note that each level's single block at index M is the same as next level's
// two blocks at index (M * 2). In other words:
// Level 0 | 00000000 |
// Level 1 | 00001111 |
// Level 2 | 00112233 |
// Level 3 | 01234567 |
// ...
//
// Each block is either available(1) or not(0), and this info is stored in bitmap in the metadata area.
// Initially blocks at all levels are unavailable, except for the very first level.
// When allocating blocks, it first calculates right level for the given size, and then
// looks for the suitable block in that level.
// If it wasn't found, it keeps decreasing level until something is found. Then it splits blocks:
// 1. Mark the block as unavailable
// 2. Move to the next level, and mark corresponding blocks as available.
// 3. If we haven't reached the level for given size, go to 1.
//    (In this case we will use of the blocks we just marked as available above)
// 4. Return one of the blocks we made above(by marking it as unavilable).
//
// Deallocating works in reverse(who's surprised?).
// 1. Mark the block as available.
// 2. If neighbor block is also available, mark both blocks as unavailable, decrease level, and mark
//    the corresponding block as available.
// 3. Repeat 2 until neighbor is not marked as available, or there is no neighbor(i.e. The first level).

typedef struct PAGE_POOL_SIZES {
    long page_count;
    long bit_count;
} PAGE_POOL_SIZES;

static PAGE_POOL_SIZES calculate_page_pool_sizes(long page_count) {
    assert(page_count > 0);
    long current_page_count = page_count;
    long result_page_count = 1;
    long bit_count = 1;
    long blocks = 1;
    while (1 < current_page_count) {
        blocks *= 2;
        bit_count += blocks;
        current_page_count /= 2;
        result_page_count *= 2;
    }
    PAGE_POOL_SIZES pool_sizes;
    pool_sizes.page_count = result_page_count;
    pool_sizes.bit_count = bit_count;
    return pool_sizes;
}
static void bit_indices_range_for_level(long *start_out, long *end_out, long level) {
    long current_level = 0;
    long block_in_level = 1;
    long bit_offset = 0;
    while (current_level < level) {
        bit_offset += block_in_level;
        block_in_level *= 2;
        current_level += 1;
    }
    *start_out = bit_offset;
    *end_out = bit_offset + block_in_level - 1;
}
static long bit_idx_for_page_pool_block(long level, long block) {
    long start, end;
    bit_indices_range_for_level(&start, &end, level);
    long blocks_in_level = end - start + 1;
    assert(block < blocks_in_level);
    return start + block;
}
static long round_page_count_up_to_power_of_two(long page_count) {
    // Adjust page count to the next 2^n
    long block_size = 1;
    while (block_size < page_count) {
        block_size *= 2;
    }
    return block_size;
}
typedef struct PAGE_POOL {
    BITMAP bitmap;
    PHYS_PTR phys_base;
    long page_count;
} PAGE_POOL;

static long page_pool_block_size_to_level(PAGE_POOL const *self, long size) {
        long size_per_block = self->page_count;
        long current_level = 0;
        while (size < size_per_block) {
            current_level += 1;
            size_per_block /= 2;
        }
        return current_level;

}
static RESULT page_pool_prepare_alloc(PAGE_POOL *self,
        long *block_size_out, long *wanted_level_out, long *found_level_out, long *found_block_idx_out,
        long page_count) {
        assert(page_count != 0);
        long block_size = round_page_count_up_to_power_of_two(page_count);
        if (self->page_count < block_size) {
            return RESULT_ERR_NOT_ENOUGH_MEM;
        }
        long wanted_level = page_pool_block_size_to_level(self, block_size);
        long found_level = wanted_level;
        long found_block_idx;
        while (1) {
            long bit_start, bit_end;
            bit_indices_range_for_level(&bit_start, &bit_end, found_level);
            long found_at = bitmap_find_first_contig_set_bits(&self->bitmap, bit_start, 1);
            if (found_at != bitmap_not_found && found_at <= bit_end) {
                // Found block
                found_block_idx = found_at - bit_start;
                break;
            }
            if (found_level == 0) {
                return RESULT_ERR_NOT_ENOUGH_MEM;
            }
            found_level -= 1;
        }
        *block_size_out = block_size;
        *wanted_level_out = wanted_level;
        *found_level_out = found_level;
        *found_block_idx_out = found_block_idx;
        return RESULT_OK;

}
static RESULT page_pool_alloc(PAGE_POOL *self, PMM_ALLOCATED_PAGE_INFO *alloc_out, long page_count) {
        long block_size;
        long wanted_level;
        long found_level;
        long found_block_idx;
        RESULT res = page_pool_prepare_alloc(self, &block_size, &wanted_level, &found_level, &found_block_idx, page_count);
        if (res != RESULT_OK) {
            return res;
        }
        // If we found block at lower level, split blocks until we reach there.
        long current_level = found_level;
        long current_block_idx = found_block_idx;
        while (current_level < wanted_level) {
            // Mark current one as unavilable ======================================
            long bit_idx = bit_idx_for_page_pool_block(current_level, current_block_idx);
            bitmap_clear_bit(&self->bitmap, bit_idx);
            // Mark upper block's second block as available. =======================
            // (First block will be marked as unavailable next time, so don't touch that)
            bit_idx = bit_idx_for_page_pool_block(current_level + 1, (current_block_idx * 2) + 1);
            bitmap_set_bit(&self->bitmap, bit_idx);
            current_level += 1;
            current_block_idx *= 2;
        }
        // Mark resulting block as unavailable =====================================
        long bit_idx = bit_idx_for_page_pool_block(wanted_level, current_block_idx);
        bitmap_clear_bit(&self->bitmap, bit_idx);

        alloc_out->phys_base.phys_addr = self->phys_base.phys_addr + (block_size * current_block_idx * hal_mmu_page_size);
        alloc_out->page_count = block_size;
        return RESULT_OK;

}
static void page_pool_free(PAGE_POOL *self, PMM_ALLOCATED_PAGE_INFO const *alloc_info) {
        assert(alloc_info->page_count > 0);
        assert(alloc_info->page_count <= self->page_count);
        long offset = alloc_info->phys_base.phys_addr - self->phys_base.phys_addr;
        long pool_size = self->page_count * hal_mmu_page_size;
        long alloc_size = alloc_info->page_count * hal_mmu_page_size;
        assert(offset <= pool_size);
        assert(alloc_size <= pool_size - offset);
        long block_size = alloc_info->page_count;
        long current_block_idx = offset / alloc_size;
        long current_level = page_pool_block_size_to_level(self, block_size);
        assert(block_size <= self->page_count);

        long level = current_level;
        long idx = current_block_idx;
        while (level > 0) {
            level -= 1;
            idx /= 2;
            // Check if the block is already free in an ancestor
            long parent_bit = bit_idx_for_page_pool_block(level, idx);
            assert(!bitmap_is_bit_set(&self->bitmap, parent_bit));
        }
        while (1) {
            // Mark it as available ============================================*===
            long bit_idx = bit_idx_for_page_pool_block(current_level, current_block_idx);
            assert(!bitmap_is_bit_set(&self->bitmap, bit_idx));

            bitmap_set_bit(&self->bitmap, bit_idx);
            if (current_level == 0) {
                // No lower levels
                break;
            }
            // See if neighbor block is also available =============================
            long neighbor_bit_idx = (current_block_idx % 2 == 0) ? (bit_idx + 1) : (bit_idx - 1);
            if (!bitmap_is_bit_set(&self->bitmap, neighbor_bit_idx)) {
                // Neighbor is in use; No further action is needed.
                break;
            }
            // Combine with neighbor block, and move to lower level. ===============
            bitmap_clear_bit(&self->bitmap, bit_idx);
            bitmap_clear_bit(&self->bitmap, neighbor_bit_idx);
            current_level -= 1;
            current_block_idx /= 2;
        }

}

//==========================================================================*===

static VECTOR(PAGE_POOL) s_pools = {0};
RESULT pmm_register_phys_range(PHYS_PTR phys_base, long page_count) {
    enter_critical_section();
    assert(page_count != 0);
    assert(phys_base.phys_addr % hal_mmu_page_size == 0);

    PHYS_PTR current_base = phys_base;
    long remaining_page_count = page_count;
    while (remaining_page_count != 0) {
        BITMAP bitmap;
        RESULT res;
        long pool_size;
        PAGE_POOL_SIZES page_pool_sizes = calculate_page_pool_sizes(remaining_page_count);
        long word_count = bitmap_needed_word_count(page_pool_sizes.bit_count);
        uint32_t *bitmap_buf = (uint32_t *)heap_malloc(sizeof(uint32_t) * (size_t)word_count);
        if (bitmap_buf == NULL) {
            leave_critical_section();
            return RESULT_ERR_NOT_ENOUGH_MEM;
        }
        bitmap.words = bitmap_buf;
        bitmap.words_len = word_count;
        bitmap_set_bit(&(bitmap), 0);
        PAGE_POOL pool = {.bitmap = bitmap, .phys_base = current_base, .page_count = page_pool_sizes.page_count};
        res = vector_push(&(s_pools), &pool);
        if (res != RESULT_OK) {
            heap_free(bitmap_buf);
            leave_critical_section();
            return RESULT_ERR_NOT_ENOUGH_MEM;
        }
        pool_size = page_pool_sizes.page_count * hal_mmu_page_size;
        current_base.phys_addr = current_base.phys_addr + pool_size;
        remaining_page_count -= page_pool_sizes.page_count;
    }
    leave_critical_section();
    return RESULT_OK;
}
RESULT pmm_alloc(PMM_ALLOCATED_PAGE_INFO *alloc_out, long page_count) {
    enter_critical_section();
    assert(page_count != 0);
    for (long i = 0; i < s_pools.len; i++) {
        if (page_pool_alloc(&s_pools.data[i], alloc_out, page_count) == RESULT_OK) {
            leave_critical_section();
            return RESULT_OK;
        }
    }
    leave_critical_section();
    return RESULT_ERR_NOT_ENOUGH_MEM;
}
void pmm_allocated_page_info_release(PMM_ALLOCATED_PAGE_INFO const *self) {
    enter_critical_section();
    assert(self->phys_base.phys_addr != 0);
    assert(self->page_count != 0);
    for (long i = 0; i < s_pools.len; i++) {
        PAGE_POOL *pool = &s_pools.data[i];
        PHYS_PTR pool_data_start = pool->phys_base;
        PHYS_PTR pool_data_end = (PHYS_PTR){.phys_addr = pool_data_start.phys_addr + (hal_mmu_page_size * pool->page_count) - 1};
        if ((self->phys_base.phys_addr < pool_data_start.phys_addr) || (pool_data_end.phys_addr < self->phys_base.phys_addr)) {
            continue;
        }
        long pool_size = pool->page_count * hal_mmu_page_size;
        long alloc_size = self->page_count * hal_mmu_page_size;
        long offset = self->phys_base.phys_addr - pool->phys_base.phys_addr;
        assert(offset < pool_size);
        assert(alloc_size <= pool_size - offset);
        page_pool_free(pool, self);
        leave_critical_section();
        return;
    }
    assert(!"allocation does not belong to any pool");
}
long pmm_get_total_phys_mem_bytes(void) {
    enter_critical_section();
    long page_count = 0;
    for (long i = 0; i < s_pools.len; i++) {
        PAGE_POOL *pool = &s_pools.data[i];
        page_count += pool->page_count;
    }
    leave_critical_section();
    return page_count * hal_mmu_page_size;
}
bool pmm_overlaps_registered_phys_range(PHYS_PTR phys_base, long size) {
    if (size <= 0 || (uintptr_t)(size - 1) > UINTPTR_MAX - phys_base.phys_addr) {
        return true;
    }
    uintptr_t range_end = phys_base.phys_addr + (uintptr_t)size - 1;

    enter_critical_section();
    for (long i = 0; i < s_pools.len; i++) {
        PAGE_POOL const *pool = &s_pools.data[i];
        uintptr_t pool_start = pool->phys_base.phys_addr;
        uintptr_t pool_end = pool_start + ((uintptr_t)pool->page_count * hal_mmu_page_size) - 1;
        if (phys_base.phys_addr <= pool_end && pool_start <= range_end) {
            leave_critical_section();
            return true;
        }
    }
    leave_critical_section();
    return false;
}
void pmm_show(void) {
    printf("# Physical memory information\n");
    printf("\n");
    printf("| POOL       | BASE       | SIZE       | PAGES   |\n");
    printf("+------------+------------+------------+---------+\n");
    for (long i = 0; i < s_pools.len; i++) {
        PAGE_POOL *pool = &s_pools.data[i];
        uintptr_t phys_base = pool->phys_base.phys_addr;
        printf("| %#10lx | %#10lx | %7ldKiB | %7ld |\n", (long)(uintptr_t)pool, (long)phys_base, (pool->page_count * hal_mmu_page_size) / 1024, pool->page_count);
    }
    printf("\n");
    printf("Total memory is around %ldMiB\n", (long)pmm_get_total_phys_mem_bytes() / (1024 * 1024));
    printf("(Not including memory used for kernel image or computer itself)\n");
}
