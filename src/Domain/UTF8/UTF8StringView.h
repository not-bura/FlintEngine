#pragma once

#include "Domain/UTF8/UTF8Char.h"
#include <compare>
#include <iterator>
#include <stdexcept>
#include <string>

namespace FlintEngine
{
    // NOTE: Indexing and iteration decode code points. Slices and search offsets count bytes.
    class UTF8StringView
    {
        const char* m_pointer = "";
        ::size m_length = 0;

    public:
        using value_type = UTF8Char;

        class Iterator
        {
            const char* m_current = nullptr;
            const char* m_end = nullptr;

        public:
            using value_type = UTF8Char;
            using difference_type = std::ptrdiff_t;
            using iterator_category = std::input_iterator_tag;
            using pointer = void;
            using reference = UTF8Char;

            constexpr Iterator() noexcept = default;
            constexpr Iterator(const char* current, const char* end) noexcept
                : m_current(current)
                , m_end(end)
            {
            }

            constexpr UTF8Char operator * () const
            {
                return UTF8Char::Decode(m_current, m_end - m_current);
            }

            constexpr Iterator& operator ++ ();
            constexpr Iterator operator ++ (int);

            constexpr bool operator == (const Iterator&) const noexcept = default;
        };

        static constexpr ::size NPOS = static_cast<::size>(-1);
        constexpr UTF8StringView() noexcept = default;
        constexpr UTF8StringView(const char* source, ::size length) noexcept
            : m_pointer(source)
            , m_length(length)
        {
        }
        constexpr UTF8StringView(const char* source) noexcept
            : UTF8StringView(source, std::char_traits<char>::length(source))
        {
        }
        UTF8StringView(const char8_t* source, ::size length) noexcept
            : UTF8StringView(reinterpret_cast<const char*>(source), length)
        {
        }
        UTF8StringView(const char8_t* source) noexcept
            : UTF8StringView(reinterpret_cast<const char*>(source))
        {
        }

        constexpr const char* data() const noexcept
        {
            return m_pointer;
        }
        constexpr Iterator begin() const noexcept
        {
            return Iterator(m_pointer, m_pointer + m_length);
        }
        constexpr Iterator end() const noexcept
        {
            return Iterator(m_pointer + m_length, m_pointer + m_length);
        }
        constexpr ::size size() const noexcept
        {
            return m_length;
        }
        constexpr bool empty() const noexcept
        {
            return !m_length;
        }
        constexpr ::size ByteLength() const noexcept
        {
            return m_length;
        }
        constexpr UTF8Byte ByteAt(::size offset) const;
        constexpr ::size Length() const;
        constexpr ::size ByteOffset(::size index) const;
        constexpr UTF8Char operator [] (::size index) const;
        constexpr UTF8Char front() const
        {
            return *begin();
        }
        constexpr UTF8Char back() const;

        constexpr void remove_prefix(::size count) noexcept;
        constexpr void remove_suffix(::size count) noexcept
        {
            m_length -= count;
        }

        constexpr UTF8StringView substr(::size offset, ::size count = NPOS) const;

        constexpr int Compare(UTF8StringView other) const noexcept;

        constexpr bool starts_with(UTF8Char value) const noexcept
        {
            char _bytes[4]{};
            return starts_with({ _bytes, value.Encode(_bytes) });
        }
        constexpr bool ends_with(UTF8Char value) const noexcept
        {
            char _bytes[4]{};
            return ends_with({ _bytes, value.Encode(_bytes) });
        }
        constexpr bool starts_with(UTF8StringView value) const noexcept
        {
            return value.size() <= size() && !substr(0, value.size()).Compare(value);
        }
        constexpr bool ends_with(UTF8StringView value) const noexcept
        {
            return value.size() <= size() && !substr(size() - value.size()).Compare(value);
        }
        constexpr ::size find(UTF8Char value, ::size offset = 0) const noexcept;
        constexpr ::size find(UTF8StringView value, ::size offset = 0) const noexcept;
        constexpr ::size find_first_of(UTF8StringView chars, ::size offset = 0) const noexcept;
        constexpr ::size find_first_not_of(UTF8StringView chars, ::size offset = 0) const noexcept;
        constexpr ::size find_first_not_of(UTF8Char value, ::size offset = 0) const noexcept;
        constexpr ::size find_last_not_of(UTF8StringView chars) const noexcept;
        constexpr ::size find_last_not_of(UTF8Char value) const noexcept;
    };

    constexpr bool operator == (UTF8StringView left, UTF8StringView right) noexcept
    {
        return left.size() == right.size() && !left.Compare(right);
    }

    constexpr auto operator <=> (UTF8StringView left, UTF8StringView right) noexcept
    {
        return left.Compare(right) <=> 0;
    }
}

#include "UTF8StringView.hpp"
