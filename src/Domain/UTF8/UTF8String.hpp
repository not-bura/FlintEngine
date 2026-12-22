#pragma once

namespace FlintEngine
{
    template <class T>
        requires (std::same_as<T, char> || std::same_as<T, UTF8Byte>)
    void UTF8String::push_back(T value)
    {
        AppendByte(static_cast<UTF8Byte>(value));
    }

    template <std::input_iterator I> UTF8String::UTF8String(I first, I last)
    {
        for (; first != last; ++first)
        {
            push_back(*first);
        }
    }

    template <class V>::size UTF8String::find(const V& value, ::size offset) const noexcept
    {
        return View().find(value, offset);
    }

    template <class V>::size UTF8String::find_first_not_of(const V& value, ::size offset) const noexcept
    {
        return View().find_first_not_of(value, offset);
    }

    template <class V>::size UTF8String::find_last_not_of(const V& value) const noexcept
    {
        return View().find_last_not_of(value);
    }

    template <class V> bool UTF8String::starts_with(const V& value) const noexcept
    {
        return View().starts_with(value);
    }

    template <class V> bool UTF8String::ends_with(const V& value) const noexcept
    {
        return View().ends_with(value);
    }
}
