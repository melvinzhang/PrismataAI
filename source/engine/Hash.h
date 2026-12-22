#pragma once

#include <cstdint>
#include <vector>

namespace Prismata
{

// 64-bit FNV-1a. Gives the same result in 32-bit and 64-bit builds.
class Hash
{
    uint64_t m_hash = 0xcbf29ce484222325ULL;

public:

    void add(uint64_t value)
    {
        for (int i(0); i < 8; ++i)
        {
            m_hash = (m_hash ^ (value & 0xff)) * 0x100000001b3ULL;
            value >>= 8;
        }
    }

    template <class T>
    void add(const std::vector<T> & values)
    {
        add((uint64_t)values.size());
        for (const T & value : values)
        {
            add((uint64_t)value);
        }
    }

    uint64_t get() const
    {
        return m_hash;
    }
};

}
