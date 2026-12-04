#include "GpuAllocator.h"

#include <cassert>

GpuAllocator::GpuAllocator() {
    buffer = Buffer(1024 * 1024 * 64); //64MiB standard size
    buffer.bind_buffer_base(2);
}

std::uint32_t GpuAllocator::get_base(std::uint32_t index, std::uint32_t count) {
    if (count == 0) {
        return 0; //unused voxel address, so this is OK
    }

    // TODO: upgrade count to the next available power of 2

    auto result = index_to_allocation.find(index);
    if (result == index_to_allocation.end()) {
        return allocate(index, count); // new index
    }

    Allocation allocation = result->second;

    // reuse existing allocation block if big enough
    if (count == allocation.size) {
        return allocation.offset; //same size
    }

    if (count <= allocation.size) {
        // free leftover memory
        // merge with right free list member if possible
        Allocation released = {allocation.offset + count, allocation.size - count};
        auto next = free_list.lower_bound(released.offset);
        if (next != free_list.end() &&
            released.offset + released.size == next->first) {
            released.size += next->second;
            free_list.erase(next);
        }
        free_list.emplace(released.offset, released.size);

        return allocation.offset;
    }

    // need to resize buffer
    return reallocate(index, count, allocation);
}

std::uint32_t GpuAllocator::allocate(std::uint32_t index, std::uint32_t count) {
    assert(count <= 512 * 64); // max size: 32KiB

    // check for big enough free list chunk first
    for (auto it = free_list.begin(); it != free_list.end(); ++it) {
        const auto offset = it->first;
        const auto free_size = it->second;

        if (free_size >= count) {
            free_list.erase(it);

            if (free_size > count) {
                free_list.emplace(offset + count, free_size - count);
            }

            index_to_allocation[index] = {offset, count};
            return offset;
        }
    }

    // divide offset by 4 to count in uints
    std::uint32_t offset = current_offset >> 2;
    index_to_allocation[index] = {offset, count};
    current_offset += count;

    // reallocate buffer to bigger size when needed
    if (current_offset > buffer.size()) {
        Buffer new_buffer(buffer.size() * 2);
        new_buffer.copy_from(buffer);
        buffer = std::move(new_buffer);
        buffer.bind_buffer_base(2);
    }

    return offset;
}

std::uint32_t GpuAllocator::reallocate(
    std::uint32_t index, std::uint32_t count, Allocation prev_alloc
) {
    // allocate first to prevent extra free_list overhead
    const std::uint32_t new_offset = allocate(index, count);

    // copy old alloc memory to new alloc location
    // JK, we don't do this lol
    // buffer.copy_range(prev_alloc.offset, new_offset, prev_alloc.size);

    // Insert the old block and merge with adjacent free blocks.
    Allocation released = prev_alloc;
    
    // merge with left if possible
    auto next = free_list.lower_bound(released.offset);
    if (next != free_list.begin()) {
        auto previous = std::prev(next);
        if (previous->first + previous->second == released.offset) {
            released.offset = previous->first;
            released.size += previous->second;
            free_list.erase(previous);
        }
    }

    // merge with right if possible
    next = free_list.lower_bound(released.offset);
    if (next != free_list.end() &&
        released.offset + released.size == next->first) {
        released.size += next->second;
        free_list.erase(next);
    }

    free_list.emplace(released.offset, released.size);
    return new_offset;
}
