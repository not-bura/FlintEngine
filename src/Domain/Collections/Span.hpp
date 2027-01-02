#pragma once

#include "Domain/Type.h"
#include <iterator>
#include <type_traits>
#include <utility>

namespace FlintEngine
{
    template <class T> class Span
    {
        T* m_data = nullptr;
        ::size m_size = 0;

    public:
        constexpr Span() noexcept = default;
        constexpr Span(T* data, ::size count) noexcept
            : m_data(data)
            , m_size(count)
        {
        }

        template <class R>
            requires(std::is_lvalue_reference_v<R> || std::is_const_v<T>) && requires(R& source) {
                std::size(source);
                requires std::is_convertible_v<std::remove_pointer_t<decltype(std::data(source))>(*)[], T(*)[]>;
            }
        constexpr Span(R&& source) noexcept
            : Span(std::data(source), std::size(source))
        {
        }

        template <class U>
            requires std::is_convertible_v<U (*)[], T (*)[]>
        constexpr Span(Span<U> source) noexcept
            : Span(source.data(), source.size())
        {
        }

        constexpr T* Pointer() const noexcept
        {
            return m_data;
        }
        constexpr ::size Length() const noexcept
        {
            return m_size;
        }
        constexpr T* data() const noexcept
        {
            return Pointer();
        }
        constexpr T* begin() const noexcept
        {
            return m_data;
        }
        constexpr T* end() const noexcept
        {
            return m_size ? m_data + m_size : m_data;
        }
        constexpr ::size size() const noexcept
        {
            return Length();
        }
        constexpr ::size size_bytes() const noexcept
        {
            return m_size * sizeof(T);
        }
        constexpr bool empty() const noexcept
        {
            return !m_size;
        }
        constexpr T& operator [] (::size index) const noexcept
        {
            return m_data[index];
        }
        constexpr T& front() const noexcept
        {
            return *m_data;
        }
        constexpr T& back() const noexcept
        {
            return m_data[m_size - 1];
        }
        constexpr Span first(::size count) const noexcept
        {
            return { m_data, count };
        }
        constexpr Span subspan(::size offset) const noexcept
        {
            return { offset ? m_data + offset : m_data, m_size - offset };
        }
        constexpr Span subspan(::size offset, ::size count) const noexcept
        {
            return subspan(offset).first(count);
        }
        template <::size Offset> constexpr Span subspan() const noexcept
        {
            return subspan(Offset);
        }
        template <::size Offset, ::size Count> constexpr Span subspan() const noexcept
        {
            return subspan(Offset).first(Count);
        }
    };

    template <class R> Span(R&) -> Span<std::remove_pointer_t<decltype(std::data(std::declval<R&>()))>>;
}
