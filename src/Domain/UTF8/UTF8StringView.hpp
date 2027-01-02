#pragma once

namespace FlintEngine
{
    constexpr UTF8StringView::Iterator& UTF8StringView::Iterator::operator ++ ()
    {
        m_current += (**this).GetSize();
        return *this;
    }

    constexpr UTF8StringView::Iterator UTF8StringView::Iterator::operator ++ (int)
    {
        auto _previous = *this;
        ++*this;
        return _previous;
    }

    constexpr UTF8Byte UTF8StringView::ByteAt(::size offset) const
    {
        if (offset >= m_length)
        {
            throw std::out_of_range("UTF-8 byte offset");
        }
        return static_cast<UTF8Byte>(m_pointer[offset]);
    }

    constexpr ::size UTF8StringView::Length() const
    {
        ::size _count = 0;
        for (auto it = begin(); it != end(); ++it)
        {
            ++_count;
        }
        return _count;
    }

    constexpr ::size UTF8StringView::ByteOffset(::size index) const
    {
        ::size _offset = 0;
        for (::size i = 0; i < index; ++i)
        {
            _offset += UTF8Char::Decode(m_pointer + _offset, m_length - _offset).GetSize();
        }
        return _offset;
    }

    constexpr UTF8Char UTF8StringView::operator [] (::size index) const
    {
        const auto _offset = ByteOffset(index);
        return UTF8Char::Decode(m_pointer + _offset, m_length - _offset);
    }

    constexpr UTF8Char UTF8StringView::back() const
    {
        auto _offset = m_length;
        while (_offset && (ByteAt(_offset - 1) & 0xc0) == 0x80)
        {
            --_offset;
        }
        if (!_offset)
        {
            return UTF8Char::Decode(m_pointer, m_length);
        }
        const auto _last = UTF8Char::Decode(m_pointer + _offset - 1, m_length - _offset + 1);
        if (_last.GetSize() != m_length - _offset + 1)
        {
            throw std::runtime_error("Invalid UTF-8 tail");
        }
        return _last;
    }

    constexpr void UTF8StringView::remove_prefix(::size count) noexcept
    {
        m_pointer += count;
        m_length -= count;
    }

    constexpr UTF8StringView UTF8StringView::substr(::size offset, ::size count) const
    {
        if (offset > m_length)
        {
            throw std::out_of_range("UTF8StringView offset");
        }
        const auto _left = m_length - offset;
        return { m_pointer + offset, count < _left ? count : _left };
    }

    constexpr int UTF8StringView::Compare(UTF8StringView other) const noexcept
    {
        const auto _length = m_length < other.size() ? m_length : other.size();
        const auto _order = _length ? std::char_traits<char>::compare(data(), other.data(), _length) : 0;
        if (_order)
        {
            return _order;
        }
        return (m_length > other.size()) - (m_length < other.size());
    }

    constexpr ::size UTF8StringView::find(UTF8Char value, ::size offset) const noexcept
    {
        char _bytes[4]{};
        return find({ _bytes, value.Encode(_bytes) }, offset);
    }

    constexpr ::size UTF8StringView::find(UTF8StringView value, ::size offset) const noexcept
    {
        if (value.empty())
        {
            return offset <= size() ? offset : NPOS;
        }
        while (offset < size() && value.size() <= size() - offset)
        {
            const auto* _at = std::char_traits<char>::find(data() + offset, size() - offset, value.data()[0]);
            offset = _at ? static_cast<::size>(_at - data()) : NPOS;
            if (offset == NPOS)
            {
                break;
            }
            if (substr(offset).starts_with(value))
            {
                return offset;
            }
            ++offset;
        }
        return NPOS;
    }

    constexpr ::size UTF8StringView::find_first_of(UTF8StringView chars, ::size offset) const noexcept
    {
        for (auto i = offset; i < size(); ++i)
        {
            if (chars.find({ m_pointer + i, 1 }) != NPOS)
            {
                return i;
            }
        }
        return NPOS;
    }

    constexpr ::size UTF8StringView::find_first_not_of(UTF8StringView chars, ::size offset) const noexcept
    {
        for (auto i = offset; i < size(); ++i)
        {
            if (chars.find({ m_pointer + i, 1 }) == NPOS)
            {
                return i;
            }
        }
        return NPOS;
    }

    constexpr ::size UTF8StringView::find_last_not_of(UTF8StringView chars) const noexcept
    {
        for (auto i = size(); i > 0; --i)
        {
            if (chars.find({ m_pointer + i - 1, 1 }) == NPOS)
            {
                return i - 1;
            }
        }
        return NPOS;
    }

    constexpr ::size UTF8StringView::find_first_not_of(UTF8Char value, ::size offset) const noexcept
    {
        char _bytes[4]{};
        const UTF8StringView _pattern(_bytes, value.Encode(_bytes));
        while (offset < size() && substr(offset).starts_with(_pattern))
        {
            offset += _pattern.size();
        }
        return offset < size() ? offset : NPOS;
    }

    constexpr ::size UTF8StringView::find_last_not_of(UTF8Char value) const noexcept
    {
        char _bytes[4]{};
        const UTF8StringView _pattern(_bytes, value.Encode(_bytes));
        auto _rest = *this;
        while (_rest.ends_with(_pattern))
        {
            _rest.remove_suffix(_pattern.size());
        }
        return _rest.empty() ? NPOS : _rest.size() - 1;
    }
}
