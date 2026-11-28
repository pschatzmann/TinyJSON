// Fixed-capacity array target. Its allocator follows the C++ STL convention:
// a template parameter with value_type, allocate(n) and deallocate(p, n).
// Any STL allocator works, including std::allocator<T>.
#ifndef TINYJSON_ARRAY_H
#define TINYJSON_ARRAY_H

#include <stddef.h>

namespace TinyJSON {

/// @brief Allocator over caller-owned storage. The default allocator of Array<T>.
/// Serves one request of up to capacity elements. Does not allocate and does not free.
template <typename T>
class ExternalBuffer {
public:
    typedef T value_type;

    ExternalBuffer(T* storage, size_t capacity) : storage_(storage), capacity_(capacity) {}

    T* allocate(size_t n) { return n <= capacity_ ? storage_ : 0; }
    void deallocate(T*, size_t) {}

private:
    T* storage_;
    size_t capacity_;
};

/// @brief Allocator with its buffer inside the object: no heap and no caller storage.
/// T must be a plain value type (numbers), because the buffer is not constructed.
template <typename T, size_t N>
class StaticBuffer {
public:
    typedef T value_type;

    T* allocate(size_t n) { return n <= N ? buffer_ : 0; }
    void deallocate(T*, size_t) {}

private:
    T buffer_[N];
};

/// @brief Fixed-capacity array target for paths ending in `[]`.
/// Storage comes from an STL-style allocator Alloc (default: ExternalBuffer<T>, caller storage).
/// The Reader clears the array at each parse() and appends each matching value; size() counts
/// the stored values, including after an error. A value beyond capacity() ends the parse with
/// BufferTooSmall.
template <typename T, typename Alloc = ExternalBuffer<T> >
class Array {
public:
    typedef T value_type;
    typedef Alloc allocator_type;

    // Storage from a default-constructed allocator (for allocators without state,
    // such as std::allocator<T> and the esp32-psram allocators).
    explicit Array(size_t capacity)
        : alloc_(), data_(0), capacity_(0), size_(0) {
        data_ = alloc_.allocate(capacity);
        if (data_ != 0) capacity_ = capacity;
    }

    // Allocator-based storage, for allocators that need a constructor argument.
    Array(const Alloc& alloc, size_t capacity)
        : alloc_(alloc), data_(0), capacity_(0), size_(0) {
        data_ = alloc_.allocate(capacity);
        if (data_ != 0) capacity_ = capacity;
    }

    // Caller-owned storage (the default allocator). storage must hold capacity elements.
    Array(T* storage, size_t capacity)
        : alloc_(ExternalBuffer<T>(storage, capacity)), data_(0), capacity_(0), size_(0) {
        data_ = alloc_.allocate(capacity);
        if (data_ != 0) capacity_ = capacity;
    }

    ~Array() {
        if (data_ != 0) alloc_.deallocate(data_, capacity_);
    }

    // Number of stored values (set by the Reader while parsing).
    size_t size() const { return size_; }
    size_t capacity() const { return capacity_; }
    bool empty() const { return size_ == 0; }
    void clear() { size_ = 0; }

    // Precondition: i < size(). Not checked, to keep access as cheap as a plain array.
    T& operator[](size_t i) { return data_[i]; }
    const T& operator[](size_t i) const { return data_[i]; }

    // Appends a value; returns false if the array is full.
    bool append(const T& value) {
        if (size_ >= capacity_) return false;
        data_[size_++] = value;
        return true;
    }

private:
    // An Array owns its storage, so it cannot be copied.
    Array(const Array&);
    Array& operator=(const Array&);

    Alloc alloc_;
    T* data_;
    size_t capacity_;
    size_t size_;
};

}  // namespace TinyJSON

#endif  // TINYJSON_ARRAY_H
