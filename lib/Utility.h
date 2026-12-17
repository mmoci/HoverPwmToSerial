#pragma once

#include <array>
#include <optional>
#include <vector>
#include <algorithm>

template<typename T, std::size_t SIZE>
class CircularBuffer
{
    public:
    static_assert(SIZE > 0, "SIZE must be > 0");

    void push(const T& value)
    {
        std::size_t index{};
        if(m_count < SIZE)
        {
            index = (m_start + m_count) % SIZE;
            ++m_count;
        }
        else
        {
            index = m_start;
            m_start = (m_start + 1) % SIZE;
        }
        
        m_buffer[index] = value;
    }
    
    bool pop(T& value)
    {
        if(m_count == 0)
        {
            return false;
        }
        value = m_buffer[m_start];
        m_start = (m_start+1) % SIZE;
        --m_count;
        return true;
    }
    
    std::size_t size() const
    {
        return m_count;
    }
    
    void clear()
    {
        m_buffer.fill(T{});
        m_start = 0;
        m_count = 0;
    }

    bool empty() const
    {
        return m_count == 0;
    }

    bool full() const
    {
        return m_count == SIZE;
    }
    
    // Not used commented out to avoid heap allocation
    /*std::vector<T> get() const
    {
        std::vector<T> buff{};
        for(std::size_t cnt{0}; cnt < m_count; ++cnt)
        {
            auto index = (m_start + cnt) % SIZE;
            buff.push_back(m_buffer[index]);
        }
        return buff;
    }*/
    
    std::optional<T> getLast() const
    {
        if(!m_count)
            return std::nullopt;
        
        std::size_t index {(m_start + m_count - 1) % SIZE};
        return m_buffer[index];
    }
    
    private:
    std::array<T, SIZE> m_buffer{};
    std::size_t m_start{};
    std::size_t m_count{};
};