#pragma once

#include "Domain/Collections/List.hpp"
#include <compare>

namespace FlintEngine
{
    inline constexpr ::size DynamicExtent = static_cast<::size>(-1);

    template <class T, ::size N = DynamicExtent, class A = OSAllocator> struct Array
    {
        T elements[N];
        constexpr T* Pointer() noexcept
        {
            return elements;
        }
        constexpr const T* Pointer() const noexcept
        {
            return elements;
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
            return elements;
        }
        constexpr const T* data() const noexcept
        {
            return elements;
        }
        constexpr T* begin() noexcept
        {
            return data();
        }
        constexpr const T* begin() const noexcept
        {
            return data();
        }
        constexpr T* end() noexcept
        {
            return data() + N;
        }
        constexpr const T* end() const noexcept
        {
            return data() + N;
        }
        constexpr T& operator[](::size index) noexcept
        {
            return elements[index];
        }
        constexpr const T& operator[](::size index) const noexcept
        {
            return elements[index];
        }
        constexpr const T& at(::size index) const
        {
            if (index >= N)
            {
                throw std::out_of_range("Array index");
            }
            return elements[index];
        }
        constexpr T& at(::size index)
        {
            return const_cast<T&>(std::as_const(*this).at(index));
        }
        constexpr auto operator<=>(const Array&) const = default;
    };

    template <class T, class... U> Array(T, U...) -> Array<T, 1 + sizeof...(U)>;

    template <class T, class A> class Array<T, DynamicExtent, A> : private List<T, A>
    {
    public:
        explicit Array(::size length, AllocatorTraits<A> allocator = {})
            : List<T, A>(List<T, A>::WithSize(length, allocator))
        {
        }
        Array(const Array&) = delete;
        Array& operator=(const Array&) = delete;
        Array(Array&&) noexcept = default;
        Array& operator=(Array&&) noexcept = default;
        static Array Empty(AllocatorTraits<A> allocator = {}) noexcept
        {
            return Array(0, allocator);
        }
        ::size Length() const noexcept
        {
            return this->size();
        }
        using List<T, A>::Pointer;
        using List<T, A>::size;
        using List<T, A>::data;
        using List<T, A>::begin;
        using List<T, A>::end;
        using List<T, A>::operator[];
        using List<T, A>::at;
    };
}
