#pragma once

#include "Buffer.h"
#include <cstdint>
#include <map>
#include <unordered_map>

struct Allocation {
    std::uint32_t offset;
    std::uint32_t size;
};

class GpuAllocator {
public:
    GpuAllocator();
    std::uint32_t get_base(std::uint32_t index, std::uint32_t count);

private:
    std::uint32_t allocate(std::uint32_t index, std::uint32_t count);
    std::uint32_t reallocate(
        std::uint32_t index,
        std::uint32_t count,
        Allocation prev_alloc
    );
    void release(Allocation allocation);

    std::uint32_t current_offset = 0;
    
    std::unordered_map<std::uint32_t, Allocation> index_to_allocation;
    std::map<std::uint32_t, std::uint32_t> free_list;
    
    Buffer buffer;
};
