#include "GpuAllocator.h"

#include <cassert>

GpuAllocator::GpuAllocator() {
    buffer = Buffer(1024 * 1024 * 64); //64MiB standard size
    buffer.bind_buffer_base(2);
}

std::uint32_t GpuAllocator::get_base(
    std::uint32_t index,
    std::uint32_t count
) {
    // auto result = index_to_base.find(index);
    // if (result != index_to_base.end()) {
    //     return result->second;
    // }
    //
    // (void)count;
    // std::uint32_t base = current_offset >> 2;
    // index_to_base[index] = base;
    //
    // current_offset += 512 * 64;
    //
    // if (current_offset > buffer.size()) {
    //     Buffer new_buffer(buffer.size() * 2);
    //     new_buffer.copy_from(buffer);
    //     buffer = std::move(new_buffer);
    //     buffer.bind_buffer_base(2);
    // }
    //
    // return base;



    auto result = index_to_allocation.find(index);
    if (count == 0) {
        if (result != index_to_allocation.end()) {
            release(result->second);
            index_to_allocation.erase(result);
        }
        return 0;
    }

    // The GPU buffer is byte-addressed, but the shader base is a uint index.
    count = (count + 3u) & ~3u;

    if (result == index_to_allocation.end()) {
        // allocate and divide by four for shader address
        return allocate(index, count) / 4u;
    }

    Allocation& allocation = result->second;

    if (count == allocation.size) {
        return allocation.offset / 4u;
    }

    if (count < allocation.size) {
        Allocation released{
            allocation.offset + count,
            allocation.size - count
        };

        allocation.size = count;
        release(released);
        return allocation.offset / 4u;
    }

    return reallocate(index, count, allocation) / 4u;
}

std::uint32_t GpuAllocator::allocate(
    std::uint32_t index,
    std::uint32_t count
) {
    assert(count <= 512 * 64);

    for (auto it = free_list.begin(); it != free_list.end(); ++it) {
        const std::uint32_t offset = it->first;
        const std::uint32_t free_size = it->second;

        if (free_size >= count) {
            free_list.erase(it);

            if (free_size > count) {
                free_list.emplace(offset + count, free_size - count);
            }

            index_to_allocation[index] = {offset, count};
            return offset;
        }
    }

    // Allocator offsets and sizes are both in bytes.
    const std::uint32_t offset = current_offset;
    index_to_allocation[index] = {offset, count};
    current_offset += count;

    while (current_offset > buffer.size()) {
        Buffer new_buffer(buffer.size() * 2);
        new_buffer.copy_from(buffer);
        buffer = std::move(new_buffer);
        buffer.bind_buffer_base(2);
    }

    return offset;
}

void GpuAllocator::release(Allocation allocation) {
    if (allocation.size == 0) {
        return;
    }

    auto next = free_list.lower_bound(allocation.offset);

    if (next != free_list.begin()) {
        auto previous = std::prev(next);
        if (previous->first + previous->second == allocation.offset) {
            allocation.offset = previous->first;
            allocation.size += previous->second;
            free_list.erase(previous);
        }
    }

    next = free_list.lower_bound(allocation.offset);
    if (next != free_list.end() &&
        allocation.offset + allocation.size == next->first) {
        allocation.size += next->second;
        free_list.erase(next);
    }

    free_list.emplace(allocation.offset, allocation.size);
}

std::uint32_t GpuAllocator::reallocate(
    std::uint32_t index,
    std::uint32_t count,
    Allocation prev_alloc
) {
    const std::uint32_t new_offset = allocate(index, count);
    release(prev_alloc);
    return new_offset;
}
