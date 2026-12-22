#pragma once

#include "Domain/Type.h"
#include <iterator>
#include <type_traits>
#include <utility>

namespace FlintStd
{
    template <class T> class span
    {
        T* m_data = nullptr;
        ::size m_size = 0;

    public:
        constexpr span() noexcept = default;
        constexpr span(T* data, ::size count) noexcept
            : m_data(data)
            , m_size(count)
        {
        }

        template <class R>
            requires(std::is_lvalue_reference_v<R> || std::is_const_v<T>) && requires(R& source) {
                std::size(source);
                requires std::is_convertible_v<std::remove_pointer_t<decltype(std::data(source))>(*)[], T(*)[]>;
            }
        constexpr span(R&& source) noexcept
            : span(std::data(source), std::size(source))
        {
        }

        template <class U>
            requires std::is_convertible_v<U (*)[], T (*)[]>
        constexpr span(span<U> source) noexcept
            : span(source.data(), source.size())
        {
        }

        constexpr T* data() const noexcept
        {
            return m_data;
        }
        constexpr T* begin() const noexcept
        {
            return m_data;
        }
        constexpr T* end() const noexcept
        {
            return m_data + m_size;
        }
        constexpr ::size size() const noexcept
        {
            return m_size;
        }
        constexpr ::size size_bytes() const noexcept
        {
            return m_size * sizeof(T);
        }
        constexpr bool empty() const noexcept
        {
            return !m_size;
        }
        constexpr T& operator[](::size index) const noexcept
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
        constexpr span first(::size count) const noexcept
        {
            return { m_data, count };
        }
        constexpr span subspan(::size offset) const noexcept
        {
            return { m_data + offset, m_size - offset };
        }
        template <::size Offset> constexpr span subspan() const noexcept
        {
            return subspan(Offset);
        }
        template <::size Offset, ::size Count> constexpr span subspan() const noexcept
        {
            return subspan(Offset).first(Count);
        }
    };

    template <class R> span(R&) -> span<std::remove_pointer_t<decltype(std::data(std::declval<R&>()))>>;
}
