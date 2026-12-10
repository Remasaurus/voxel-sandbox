#pragma once

#include <vector>

class Buffer {
public:
    Buffer() = default;
    Buffer(unsigned buffer_size, unsigned usage = 0);
    Buffer(Buffer &&);
    Buffer(const Buffer &) = delete;
    Buffer &operator=(Buffer &&);
    Buffer &operator=(const Buffer &) = delete;
    ~Buffer();

    template<typename T>
    void write(const std::vector<T>& data) {
        write(0, data.size() * sizeof(T), data.data());
    }

    template<typename T>
    void write(unsigned offset, const std::vector<T>& data) {
        write(offset, data.size() * sizeof(T), data.data());
    }

    void write(unsigned offset, unsigned size, const void* data);
    void read(unsigned offset, unsigned size, void* data);

    void copy_from(Buffer& buf);

    void bind(unsigned target);
    void bind_buffer_base(unsigned binding);
    void bind_buffer_range(unsigned binding, unsigned offset, unsigned size);

    unsigned size() { return buffer_size_; }

    void* map(unsigned access) {
        return map(0, buffer_size_, access);
    }
    void* map(unsigned offset, unsigned length, unsigned access);
    void unmap();


private:
    void delete_buffer();

    unsigned buffer = 0;
    unsigned buffer_size_ = 0;
};
