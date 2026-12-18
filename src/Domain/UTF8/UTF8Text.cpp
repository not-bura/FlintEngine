#include "UTF8Text.h"
#include "Domain/Type.h"
#include <stdexcept>

namespace FlintEngine
{
    UTF8Text::UTF8Text(std::string bytes)
        : m_bytes(std::move(bytes))
    {
        // NOTE: Reject overlong encodings, surrogate code points and values above U+10FFFF.
        for (size_t i = 0; i < m_bytes.size();)
        {
            const auto _lead = static_cast<ui1>(m_bytes[i++]);
            if (_lead < 0x80)
            {
                continue;
            }
            const size_t _count = _lead < 0xe0 ? 1 : _lead < 0xf0 ? 2 : 3;
            if (_lead < 0xc2 || _lead > 0xf4 || m_bytes.size() - i < _count)
            {
                throw std::runtime_error("Invalid UTF-8 sequence");
            }
            const auto _first = static_cast<ui1>(m_bytes[i]);
            if ((_lead == 0xe0 && _first < 0xa0) || (_lead == 0xed && _first >= 0xa0) ||
                (_lead == 0xf0 && _first < 0x90) || (_lead == 0xf4 && _first >= 0x90))
            {
                throw std::runtime_error("Invalid UTF-8 code point");
            }
            for (size_t j = 0; j < _count; ++j)
            {
                if ((m_bytes[i++] & 0xc0) != 0x80)
                {
                    throw std::runtime_error("Invalid UTF-8 continuation");
                }
            }
        }
    }
}
