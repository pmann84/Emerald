#pragma once

#include <algorithm>
#include <cstddef>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>
#include <vector>

// Hands out objects that all live until the arena is destroyed.
// Memory is taken in blocks, and a new block is added whenever the current one is full.
class ArenaAllocator
{
public:
    explicit ArenaAllocator(size_t blockSize) : m_blockSize(blockSize) {}
    ArenaAllocator(const ArenaAllocator& other) = delete;
    ArenaAllocator& operator=(const ArenaAllocator& other) = delete;

    ~ArenaAllocator()
    {
        for (auto it = m_destructors.rbegin(); it != m_destructors.rend(); ++it)
        {
            it->destroy(it->object);
        }
    }

    template<typename T, typename... Args>
    T* alloc(Args&&... args)
    {
        T* object = new (allocateBytes(sizeof(T), alignof(T))) T{std::forward<Args>(args)...};
        if constexpr (!std::is_trivially_destructible_v<T>)
        {
            m_destructors.push_back({ object, [](void* o) { static_cast<T*>(o)->~T(); } });
        }
        return object;
    }

private:
    struct Destructor
    {
        void* object;
        void (*destroy)(void*);
    };

    void* allocateBytes(size_t size, size_t alignment)
    {
        void* position = m_position;
        if (position == nullptr || std::align(alignment, size, position, m_remaining) == nullptr)
        {
            m_remaining = std::max(m_blockSize, size + alignment);
            m_blocks.push_back(std::make_unique<std::byte[]>(m_remaining));
            position = m_blocks.back().get();
            std::align(alignment, size, position, m_remaining);
        }
        m_position = static_cast<std::byte*>(position) + size;
        m_remaining -= size;
        return position;
    }

    size_t m_blockSize;
    size_t m_remaining = 0;
    std::byte* m_position = nullptr;
    std::vector<std::unique_ptr<std::byte[]>> m_blocks;
    std::vector<Destructor> m_destructors;
};
