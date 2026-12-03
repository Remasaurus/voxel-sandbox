#include "GpuAllocator.h"

GpuAllocator::GpuAllocator() {
    buffer = Buffer(65536);
    buffer.bind_buffer_base(2);
}

std::uint32_t GpuAllocator::get_base(unsigned index, unsigned count) {
    auto result = index_to_pointer.find(index);
    if (result != index_to_pointer.end()) {
        return result->second;
    }

    unsigned offset = current_offset / 4;
    index_to_pointer[index] = offset;

    // TODO: make more efficient
    assert(count <= 512 * 64); // max size
    current_offset += 512 * 64;

    if (current_offset > buffer.size()) {
        Buffer new_buffer(buffer.size() * 2);
        new_buffer.copy_from(buffer);
        buffer = std::move(new_buffer);
        buffer.bind_buffer_base(2);
    }

    return offset;
}

