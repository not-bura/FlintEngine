#pragma once

namespace FlintEngine
{
    constexpr UTF8Char::UTF8Char(char32_t value)
        : m_value(value)
    {
        if (value > 0x10ffff || (value >= 0xd800 && value <= 0xdfff))
        {
            throw std::invalid_argument("Invalid Unicode scalar");
        }
    }

    constexpr ui1 UTF8Char::GetSize() const noexcept
    {
        return m_value < 0x80 ? 1 : m_value < 0x800 ? 2 : m_value < 0x10000 ? 3 : 4;
    }

    constexpr ui1 UTF8Char::Encode(char (&buffer)[4]) const noexcept
    {
        const auto _width = GetSize();
        auto _value = m_value;
        for (auto i = _width - 1; i > 0; --i)
        {
            buffer[i] = static_cast<char>(0x80 | (_value & 0x3f));
            _value >>= 6;
        }
        const auto _prefix = _width == 1 ? 0 : _width == 2 ? 0xc0 : _width == 3 ? 0xe0 : 0xf0;
        buffer[0] = static_cast<char>(_prefix | _value);
        return _width;
    }

    constexpr UTF8Char UTF8Char::Decode(const char* data, ::size remaining)
    {
        if (!remaining)
        {
            throw std::out_of_range("UTF-8 character index");
        }

        const auto _lead = static_cast<ui1>(*data);
        if (_lead < 0x80)
        {
            return _lead;
        }

        const ::size _width = _lead < 0xe0 ? 2 : _lead < 0xf0 ? 3 : 4;
        if (_lead < 0xc2 || _lead > 0xf4 || remaining < _width)
        {
            throw std::runtime_error("Invalid UTF-8 sequence");
        }

        char32_t _value = _lead & (0x7f >> _width);
        for (::size i = 1; i < _width; ++i)
        {
            const auto _byte = static_cast<ui1>(data[i]);
            if ((_byte & 0xc0) != 0x80)
            {
                throw std::runtime_error("Invalid UTF-8 continuation");
            }
            _value = (_value << 6) | (_byte & 0x3f);
        }

        if ((_width == 3 && _value < 0x800) || (_width == 4 && _value < 0x10000) ||
            (_value >= 0xd800 && _value <= 0xdfff) || _value > 0x10ffff)
        {
            throw std::runtime_error("Invalid UTF-8 code point");
        }
        return _value;
    }
}
