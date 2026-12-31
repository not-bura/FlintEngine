#pragma once

#include "Domain/Collections/List.hpp"
#include "Domain/UTF8/UTF8StringView.h"
#include <iterator>

namespace FlintEngine
{
    // NOTE: The terminator belongs to storage, not the logical byte sequence.
    class UTF8String
    {
        List<UTF8Byte> m_bytes;
        UTF8Byte m_zero = u8'\0';

        static ::size Storage(::size length);

        void Replace(::size at, ::size count, UTF8StringView value);

    public:
        using value_type = UTF8Char;
        static constexpr ::size NPOS = UTF8StringView::NPOS;
        UTF8String() = default;
        UTF8String(const char* source);
        UTF8String(const char* source, ::size length);
        explicit UTF8String(UTF8StringView source);
        UTF8String(::size length, UTF8Byte value);
        template <std::input_iterator I> UTF8String(I first, I last);

        const UTF8Byte* data() const noexcept;
        UTF8Byte* data() noexcept;

        // NOTE: Narrow byte access is for native APIs and binary I/O.
        const char* Bytes() const noexcept;
        char* Bytes() noexcept;
        const char* c_str() const noexcept;
        ::size size() const noexcept;
        bool empty() const noexcept;
        UTF8StringView::Iterator begin() const noexcept;
        UTF8StringView::Iterator end() const noexcept;
        ::size Length() const;
        ::size ByteLength() const noexcept;
        UTF8Byte& ByteAt(::size offset);
        UTF8Byte ByteAt(::size offset) const;
        UTF8Char operator[](::size index) const;
        UTF8Char front() const;
        UTF8Char back() const;
        void Set(::size index, UTF8Char value);

        UTF8StringView View() const noexcept;
        operator UTF8StringView() const noexcept;

        void reserve(::size length);
        void resize(::size length, UTF8Byte fill = {});
        void clear() noexcept;
        void swap(UTF8String& other) noexcept;
        void push_back(UTF8Char value);
        void AppendByte(UTF8Byte value);
        template <class T>
            requires (std::same_as<T, char> || std::same_as<T, UTF8Byte>)
        void push_back(T value);
        void pop_back();
        UTF8String& append(UTF8StringView value);
        UTF8String& append(const char* data, ::size length);
        UTF8String& append(UTF8StringView value, ::size offset, ::size count);
        UTF8String& operator+=(UTF8StringView value);
        UTF8String& operator+=(UTF8Char value);
        void erase(::size at, ::size count = NPOS);
        void insert(::size at, UTF8StringView value);
        void replace(::size at, ::size count, ::size length, UTF8Byte value);
        void replace(::size at, ::size count, UTF8StringView value, ::size offset, ::size length);
        UTF8String substr(::size offset, ::size length = NPOS) const;
        int compare(::size offset, ::size length, UTF8StringView text) const;
        template <class V>
        ::size find(const V& value, ::size offset = 0) const noexcept;
        template <class V>
        ::size find_first_not_of(const V& value, ::size offset = 0) const noexcept;
        template <class V>
        ::size find_last_not_of(const V& value) const noexcept;
        template <class V> bool starts_with(const V& value) const noexcept;
        template <class V> bool ends_with(const V& value) const noexcept;
    };

    UTF8String operator+(UTF8StringView left, UTF8StringView right);
    UTF8String operator+(UTF8StringView left, UTF8Char right);
}

#include "UTF8String.hpp"
