#include "UTF8String.h"
#include <cstring>
#include <functional>

namespace FlintEngine
{
    ::size UTF8String::Storage(::size length)
    {
        if (length == npos)
        {
            throw std::length_error("UTF8String length");
        }
        return length + 1;
    }

    void UTF8String::Replace(::size at, ::size count, UTF8StringView value)
    {
        const auto _old = size();
        if (at > _old)
        {
            throw std::out_of_range("UTF8String offset");
        }
        if (count > _old - at)
        {
            count = _old - at;
        }
        if (value.size() >= npos - (_old - count))
        {
            throw std::length_error("UTF8String length");
        }
        const auto _length = _old - count + value.size();
        // NOTE: A borrowed slice may overlap the edit or be invalidated by growth.
        if (!value.empty() && !std::less<const char*>{}(value.data(), Bytes()) &&
            !std::less<const char*>{}(Bytes() + size(), value.data()))
        {
            const UTF8String _copy(value);
            Replace(at, count, _copy);
            return;
        }
        if (_length > _old)
        {
            resize(_length);
        }
        if (count != value.size() && at + count < _old)
        {
            std::memmove(data() + at + value.size(), data() + at + count, _old - at - count);
        }
        if (!value.empty())
        {
            std::memcpy(data() + at, value.data(), value.size());
        }
        if (_length < _old)
        {
            resize(_length);
        }
    }

    UTF8String::UTF8String(const char* source)
        : UTF8String(UTF8StringView(source))
    {
    }

    UTF8String::UTF8String(const char* source, ::size length)
        : UTF8String(UTF8StringView(source, length))
    {
    }

    UTF8String::UTF8String(UTF8StringView source)
    {
        append(source);
    }

    UTF8String::UTF8String(::size length, UTF8Byte value)
    {
        resize(length, value);
    }

    const char* UTF8String::Bytes() const noexcept
    {
        return reinterpret_cast<const char*>(data());
    }

    char* UTF8String::Bytes() noexcept
    {
        return reinterpret_cast<char*>(data());
    }

    const char* UTF8String::c_str() const noexcept
    {
        return Bytes();
    }

    ::size UTF8String::size() const noexcept
    {
        return m_bytes.empty() ? 0 : m_bytes.size() - 1;
    }

    bool UTF8String::empty() const noexcept
    {
        return !size();
    }

    UTF8Byte* UTF8String::data() noexcept
    {
        return m_bytes.empty() ? &m_zero : m_bytes.data();
    }
    const UTF8Byte* UTF8String::data() const noexcept
    {
        return m_bytes.empty() ? &m_zero : m_bytes.data();
    }
    UTF8StringView::Iterator UTF8String::begin() const noexcept
    {
        return View().begin();
    }
    UTF8StringView::Iterator UTF8String::end() const noexcept
    {
        return View().end();
    }
    ::size UTF8String::Length() const
    {
        return View().Length();
    }
    ::size UTF8String::ByteLength() const noexcept
    {
        return size();
    }
    UTF8Byte& UTF8String::ByteAt(::size offset)
    {
        if (offset >= size())
        {
            throw std::out_of_range("UTF-8 byte offset");
        }
        return m_bytes[offset];
    }
    UTF8Byte UTF8String::ByteAt(::size offset) const
    {
        return View().ByteAt(offset);
    }
    UTF8Char UTF8String::operator[](::size index) const
    {
        return View()[index];
    }
    UTF8Char UTF8String::front() const
    {
        return View().front();
    }
    UTF8Char UTF8String::back() const
    {
        return View().back();
    }
    void UTF8String::Set(::size index, UTF8Char value)
    {
        const auto _at = View().ByteOffset(index);
        const auto _width = UTF8Char::Decode(Bytes() + _at, size() - _at).GetSize();
        char _bytes[4]{};
        Replace(_at, _width, { _bytes, value.Encode(_bytes) });
    }

    UTF8StringView UTF8String::View() const noexcept
    {
        return { Bytes(), size() };
    }

    UTF8String::operator UTF8StringView() const noexcept
    {
        return View();
    }

    void UTF8String::reserve(::size length)
    {
        m_bytes.reserve(Storage(length));
    }

    void UTF8String::resize(::size length, UTF8Byte fill)
    {
        const auto _old = size();
        if (!length)
        {
            clear();
            return;
        }
        m_bytes.resize(Storage(length));
        if (length > _old && fill)
        {
            std::memset(data() + _old, fill, length - _old);
        }
        data()[length] = {};
    }

    void UTF8String::clear() noexcept
    {
        m_bytes.clear();
    }

    void UTF8String::swap(UTF8String& other) noexcept
    {
        m_bytes.swap(other.m_bytes);
    }

    void UTF8String::push_back(UTF8Char value)
    {
        char _bytes[4]{};
        append(_bytes, value.Encode(_bytes));
    }

    void UTF8String::AppendByte(UTF8Byte value)
    {
        const auto _old = size();
        resize(_old + 1);
        data()[_old] = value;
    }

    void UTF8String::pop_back()
    {
        resize(size() - back().GetSize());
    }

    UTF8String& UTF8String::append(UTF8StringView value)
    {
        Replace(size(), 0, value);
        return *this;
    }

    UTF8String& UTF8String::append(const char* data, ::size length)
    {
        return append({ data, length });
    }

    UTF8String& UTF8String::append(UTF8StringView value, ::size offset, ::size count)
    {
        return append(value.substr(offset, count));
    }

    UTF8String& UTF8String::operator+=(UTF8StringView value)
    {
        return append(value);
    }

    UTF8String& UTF8String::operator+=(UTF8Char value)
    {
        push_back(value);
        return *this;
    }

    void UTF8String::erase(::size at, ::size count)
    {
        Replace(at, count, {});
    }

    void UTF8String::insert(::size at, UTF8StringView value)
    {
        Replace(at, 0, value);
    }

    void UTF8String::replace(::size at, ::size count, ::size length, UTF8Byte value)
    {
        Replace(at, count, UTF8String(length, value));
    }

    void UTF8String::replace(::size at, ::size count, UTF8StringView value, ::size offset, ::size length)
    {
        Replace(at, count, value.substr(offset, length));
    }

    UTF8String UTF8String::substr(::size offset, ::size length) const
    {
        return UTF8String(View().substr(offset, length));
    }

    int UTF8String::compare(::size offset, ::size length, UTF8StringView text) const
    {
        return View().substr(offset, length).Compare(text);
    }

    UTF8String operator+(UTF8StringView left, UTF8StringView right)
    {
        UTF8String _result(left);
        _result += right;
        return _result;
    }

    UTF8String operator+(UTF8StringView left, UTF8Char right)
    {
        UTF8String _result(left);
        _result.push_back(right);
        return _result;
    }
}
