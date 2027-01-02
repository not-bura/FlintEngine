#pragma once

#include "Domain/Collections/List.hpp"
#include <algorithm>
#include <compare>
#include <initializer_list>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace FlintEngine
{
    inline constexpr ::size DYNAMIC_EXTENT = static_cast<::size>(-1);

    template <class T, ::size N = DYNAMIC_EXTENT, class A = OSAllocator>
    struct Array
    {
    private:
        T m_buffer[N];

    public:
        constexpr Array() = default;

        // NOTE: Check narrowing at the call site while numeric literals are still constant expressions.
        constexpr Array(std::initializer_list<std::type_identity_t<T>> values)
            requires std::is_arithmetic_v<T>
            : m_buffer{}
        {
            if (values.size() > N)
            {
                throw std::length_error("Too many Array elements");
            }
            std::copy(values.begin(), values.end(), m_buffer);
        }

        template <class... U>
            requires (!std::is_arithmetic_v<T> && sizeof...(U) > 0 && sizeof...(U) <= N && (std::is_convertible_v<U&&, T> && ...))
        constexpr Array(U&&... values)
            : m_buffer{ std::forward<U>(values)... }
        {
        }

        static constexpr Array Filled(const T& value)
        {
            Array _result{};
            for (auto& element : _result)
            {
                element = value;
            }
            return _result;
        }

        constexpr T* Pointer() noexcept
        {
            return m_buffer;
        }
        constexpr const T* Pointer() const noexcept
        {
            return m_buffer;
        }

        constexpr ::size Length() const noexcept
        {
            return N;
        }

        constexpr ::size size() const noexcept
        {
            return N;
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
            return m_buffer + N;
        }
        constexpr const T* end() const noexcept
        {
            return m_buffer + N;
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
            if (index >= N)
            {
                throw std::out_of_range("Array index");
            }

            return m_buffer[index];
        }
        constexpr T& at(::size index)
        {
            return const_cast<T&>(std::as_const(*this).at(index));
        }

        constexpr auto operator <=> (const Array&) const = default;
    };

    template <class T, class... U>
    Array(T, U...) -> Array<T, 1 + sizeof...(U)>;

    template <class T, class A>
    class Array<T, DYNAMIC_EXTENT, A>
        : private List<T, A>
    {
    public:
        explicit Array(::size length, AllocatorTraits<A> allocator = {})
            : List<T, A>(List<T, A>::WithSize(length, allocator))
        {
        }

        Array(const Array&) = delete;
        Array& operator = (const Array&) = delete;

        Array(Array&&) noexcept = default;
        Array& operator = (Array&&) noexcept = default;

        static Array Empty(AllocatorTraits<A> allocator = {}) noexcept
        {
            return Array(0, allocator);
        }

        constexpr ::size Length() const noexcept
        {
            return this->size();
        }

        using List<T, A>::Pointer;
        using List<T, A>::size;
        using List<T, A>::data;
        using List<T, A>::begin;
        using List<T, A>::end;
        using List<T, A>::operator [];
        using List<T, A>::at;
    };
}
