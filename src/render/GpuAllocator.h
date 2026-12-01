#pragma once

#include "Buffer.h"
#include <cstdint>
#define GLM_ENABLE_EXPERIMENTAL // Needed for hashing glm::ivec3
#include <glm/gtx/hash.hpp>
#include <glm/glm.hpp>
#include <unordered_map>

class GpuAllocator {
public:
    GpuAllocator();
    std::uint32_t get_base(unsigned index, unsigned count);

private:
    std::uint32_t current_offset = 0;

    std::unordered_map<std::uint32_t, std::uint32_t> index_to_pointer;

    Buffer buffer;
};


