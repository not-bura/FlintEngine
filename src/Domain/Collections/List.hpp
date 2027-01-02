#pragma once

#include "Infrastructure/Allocator/AllocatorTraits.h"
#include <algorithm>
#include <concepts>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace FlintEngine
{
    template <class T, class A = OSAllocator>
    class List
    {
    private:
        using Traits = AllocatorTraits<A>;
#ifdef _MSC_VER
        [[msvc::no_unique_address]]
#else
        [[no_unique_address]]
#endif
        Traits m_allocator;
        T* m_buffer = nullptr;
        ::size m_size = 0;
        ::size m_capacity = 0;

        static constexpr ::size Limit() noexcept
        {
            return static_cast<::size>(PTRDIFF_MAX) / sizeof(T);
        }

        ::size Growth(::size extra) const
        {
            if (extra > Limit() - m_size)
            {
                throw std::length_error("List capacity");
            }
            return (std::max)(m_size + extra, m_capacity > Limit() / 2 ? Limit() : m_capacity * 2);
        }

        void Relocate(List& target)
        {
            for (auto& _item : *this)
            {
                target.emplace_back(std::move_if_noexcept(_item));
            }
        }

    public:
        using value_type = T;
        constexpr List() noexcept = default;

        constexpr explicit List(Traits allocator) noexcept
            : m_allocator(allocator)
        {
        }
        explicit List(::size capacity, Traits allocator = {})
            : List(allocator)
        {
            reserve(capacity);
        }

        static List WithSize(::size count, Traits allocator = {})
        {
            List _result(allocator);
            _result.resize(count);
            return _result;
        }
        static constexpr List Empty(Traits allocator = {}) noexcept
        {
            return List(allocator);
        }

        constexpr T* Pointer() noexcept
        {
            return m_buffer;
        }
        constexpr const T* Pointer() const noexcept
        {
            return m_buffer;
        }

        constexpr ::size Count() const noexcept
        {
            return size();
        }
        constexpr ::size Capacity() const noexcept
        {
            return capacity();
        }

        void Add(const T& value)
        {
            push_back(value);
        }
        void Add(T&& value)
        {
            push_back(std::move(value));
        }

        List(::size count, const T& value, Traits allocator = {})
            : List(allocator)
        {
            reserve(count);
            std::uninitialized_fill_n(m_buffer, count, value);
            m_size = count;
        }
        template <std::input_iterator I>
        List(I first, I last, Traits allocator = {})
            : List(allocator)
        {
            insert(end(), first, last);
        }
        List(std::initializer_list<T> values, Traits allocator = {})
            : List(values.begin(), values.end(), allocator)
        {
        }
        List(const List& other)
            : List(other.begin(), other.end(), other.m_allocator)
        {
        }
        List(List&& other) noexcept
            : m_allocator(other.m_allocator)
        {
            swap(other);
        }

        List& operator = (const List& other)
        {
            if (this != &other)
            {
                List(other.begin(), other.end(), m_allocator)
                    .swap(*this);
            }
            return *this;
        }
        List& operator = (List&& other) noexcept
        {
            List(std::move(other)).swap(*this);
            return *this;
        }
        List& operator = (std::initializer_list<T> values)
        {
            List other(values.begin(), values.end(), m_allocator);
            swap(other);
            return *this;
        }

        constexpr ~List()
        {
            clear();
            if (m_buffer)
            {
                m_allocator.Free(m_buffer, m_capacity * sizeof(T), alignof(T));
            }
        }

        void swap(List& other) noexcept
        {
            std::swap(m_allocator, other.m_allocator);
            std::swap(m_buffer, other.m_buffer);
            std::swap(m_size, other.m_size);
            std::swap(m_capacity, other.m_capacity);
        }

        constexpr T* data() noexcept
        {
            return m_buffer;
        }
        constexpr const T* data() const noexcept
        {
            return m_buffer;
        }

        constexpr T* begin() noexcept
        {
            return m_buffer;
        }
        constexpr const T* begin() const noexcept
        {
            return m_buffer;
        }

        constexpr T* end() noexcept
        {
            return m_buffer + m_size;
        }
        constexpr const T* end() const noexcept
        {
            return m_buffer + m_size;
        }

        constexpr auto rbegin() const noexcept
        {
            return std::make_reverse_iterator(end());
        }
        constexpr auto rend() const noexcept
        {
            return std::make_reverse_iterator(begin());
        }

        constexpr ::size size() const noexcept
        {
            return m_size;
        }
        constexpr ::size capacity() const noexcept
        {
            return m_capacity;
        }
        constexpr bool empty() const noexcept
        {
            return !m_size;
        }
        constexpr T& operator [] (::size index) noexcept
        {
            return m_buffer[index];
        }
        constexpr const T& operator [] (::size index) const noexcept
        {
            return m_buffer[index];
        }
        constexpr const T& at(::size index) const
        {
            if (index >= m_size)
            {
                throw std::out_of_range("List index");
            }
            return m_buffer[index];
        }
        constexpr T& at(::size index)
        {
            return const_cast<T&>(std::as_const(*this).at(index));
        }

        constexpr T& front() noexcept
        {
            return *m_buffer;
        }
        constexpr const T& front() const noexcept
        {
            return *m_buffer;
        }

        constexpr T& back() noexcept
        {
            return m_buffer[m_size - 1];
        }
        constexpr const T& back() const noexcept
        {
            return m_buffer[m_size - 1];
        }

        constexpr bool operator == (const List& other) const
        {
            return size() == other.size() && std::equal(begin(), end(), other.begin());
        }

        constexpr void clear() noexcept
        {
            std::destroy_n(m_buffer, m_size);
            m_size = 0;
        }
        void pop_back() noexcept
        {
            std::destroy_at(m_buffer + --m_size);
        }
        void reserve(::size count)
        {
            if (count <= m_capacity)
            {
                return;
            }
            if (count > Limit())
            {
                throw std::length_error("List capacity");
            }
            List _next(m_allocator);
            _next.m_buffer = static_cast<T*>(m_allocator.Allocate(count * sizeof(T), alignof(T)));
            if (!_next.m_buffer)
            {
                throw std::bad_alloc();
            }
            _next.m_capacity = count;
            Relocate(_next);
            swap(_next);
        }

        void resize(::size count)
        {
            if (count < m_size)
            {
                std::destroy(begin() + count, end());
            }
            else if (count > m_size)
            {
                if (count > m_capacity)
                {
                    reserve(Growth(count - m_size));
                }
                std::uninitialized_value_construct_n(end(), count - m_size);
            }
            m_size = count;
        }

        void assign(::size count, const T& value)
        {
            if (count > m_capacity)
            {
                List(count, value, m_allocator).swap(*this);
                return;
            }

            std::fill_n(m_buffer, (std::min)(m_size, count), value);

            if (count > m_size)
            {
                std::uninitialized_fill_n(end(), count - m_size, value);
            }
            else
            {
                std::destroy(begin() + count, end());
            }

            m_size = count;
        }

        template <class... Args>
        T& emplace_back(Args&&... args)
        {
            if (m_size == m_capacity)
            {
                // NOTE: Arguments may reference elements in the old storage.
                List _next(m_allocator);
                _next.reserve(Growth(1));
                T _item(std::forward<Args>(args)...);
                Relocate(_next);
                _next.emplace_back(std::move_if_noexcept(_item));
                swap(_next);
                return back();
            }
            std::construct_at(end(), std::forward<Args>(args)...);
            ++m_size;
            return back();
        }

        void push_back(const T& value)
        {
            emplace_back(value);
        }
        void push_back(T&& value)
        {
            emplace_back(std::move(value));
        }

        T* erase(T* first, T* last)
        {
            if (first != last)
            {
                auto* _end = std::move(last, end(), first);
                std::destroy(_end, end());
                m_size -= last - first;
            }
            return first;
        }
        T* erase(T* pos)
        {
            return erase(pos, pos + 1);
        }

        T* insert(T* pos, T value)
        {
            const auto _offset = pos - begin();
            push_back(std::move(value));
            std::rotate(begin() + _offset, end() - 1, end());
            return begin() + _offset;
        }
        template <std::input_iterator I>
        T* insert(T* pos, I first, I last)
        {
            const auto _offset = pos - begin();
            const auto _old = size();
            if constexpr (std::forward_iterator<I>)
            {
                const auto _count = static_cast<::size>(std::distance(first, last));
                if (_count > m_capacity - m_size)
                {
                    reserve(Growth(_count));
                }
            }
            for (; first != last; ++first)
            {
                emplace_back(*first);
            }

            if (static_cast<::size>(_offset) != _old)
            {
                std::rotate(begin() + _offset, begin() + _old, end());
            }

            return begin() + _offset;
        }
        T* insert(T* pos, std::initializer_list<T> values)
        {
            return insert(pos, values.begin(), values.end());
        }
    };
}

namespace FlintStd
{
    template <class T, class A, class Predicate>
    ::size erase_if(FlintEngine::List<T, A>& values, Predicate predicate)
    {
        auto* _first = std::remove_if(values.begin(), values.end(), predicate);
        const auto _count = values.end() - _first;
        values.erase(_first, values.end());
        return _count;
    }

    template <class T, class A, class U>
    ::size erase(FlintEngine::List<T, A>& values, const U& value)
    {
        return erase_if(values, [&](const T& item)
            {
                return item == value;
            }
        );
    }
}
