#include "Buffer.h"
#include <cassert>
#include <glad/gl.h>
#include <utility>

Buffer::Buffer(unsigned buffer_size, unsigned usage): buffer_size_(buffer_size) {
    if (!usage) {
        usage = GL_DYNAMIC_STORAGE_BIT;
    }

    assert(static_cast<int>(buffer_size) > 0);

    glCreateBuffers(1, &buffer);
    glNamedBufferStorage(
        buffer, buffer_size, nullptr, usage
    );
}

void* Buffer::map(unsigned offset, unsigned length, unsigned access) {
    assert(buffer);

    void* ptr = glMapNamedBufferRange(buffer, offset, length, access);
    // assert(ptr);

    return ptr;
}

void Buffer::unmap() {
    assert(buffer);
    glUnmapNamedBuffer(buffer);
}

Buffer::Buffer(Buffer && rhs) {
    buffer = std::exchange(rhs.buffer, 0);
    buffer_size_ = std::exchange(rhs.buffer_size_, 0);
}

Buffer& Buffer::operator=(Buffer && rhs) {
    delete_buffer();
    buffer = std::exchange(rhs.buffer, 0);
    buffer_size_ = std::exchange(rhs.buffer_size_, 0);

    return *this;
}

void Buffer::copy_from(Buffer& buf) {
    assert(buffer);
    assert(buf.buffer);

    auto min_size = std::min(buf.buffer_size_, buffer_size_);
    glCopyNamedBufferSubData(
        buf.buffer,
        buffer,
        0,
        0,
        min_size
    );
}

void Buffer::bind(unsigned target) {
    assert(buffer);
    glBindBuffer(target, buffer);
}

void Buffer::write(unsigned offset, unsigned size, const void* data) {
    assert(buffer);
    assert(offset + size <= buffer_size_);
    assert(static_cast<int>(size) > 0);
    glNamedBufferSubData(
        buffer, offset, size, data
    );
}
void Buffer::read(unsigned offset, unsigned size, void* data) {
    assert(buffer);
    assert(offset + size <= buffer_size_);
    assert(static_cast<int>(size) > 0);
    glGetNamedBufferSubData(
        buffer, offset, size, data
    );
}

void Buffer::bind_buffer_base(unsigned binding) {
    assert(buffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, binding, buffer);
}
void Buffer::bind_buffer_range(unsigned binding, unsigned offset, unsigned size) {
    assert(buffer);
    assert(offset + size <= buffer_size_);
    glBindBufferRange(GL_SHADER_STORAGE_BUFFER, binding, buffer, offset, size);
}


Buffer::~Buffer() {
    delete_buffer();
}

void Buffer::delete_buffer() {
    if (buffer) {
        glDeleteBuffers(1, &buffer);
        buffer = 0;
        buffer_size_ = 0;
    }
}

