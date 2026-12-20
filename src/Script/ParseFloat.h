#pragma once
#include <cerrno>
#include <charconv>
#include <cstdlib>
#include <string>

namespace FlintEngine::Script
{
    template<class T>
    std::from_chars_result ParseFloat(const char* begin, const char* end, T& value)
    {
        if constexpr (requires { std::from_chars(begin, end, value); })
        {
            return std::from_chars(begin, end, value);
        }
        else
        {
            // NOTE: Some libc++ toolchains only provide integral from_chars.
            const auto* _stop = begin;
            while (_stop != end && ((*_stop >= '0' && *_stop <= '9') || *_stop == '.' || *_stop == 'e' ||
                                    *_stop == 'E' || *_stop == '-' || *_stop == '+'))
            {
                ++_stop;
            }
            if (_stop == begin || *begin == '+')
            {
                return { begin, std::errc::invalid_argument };
            }
            const std::string _number(begin, _stop);
            char* _tail{};
            errno = 0;
            const auto _result = std::strtof(_number.c_str(), &_tail);
            const auto _consumed = _tail - _number.c_str();
            if (!_consumed)
            {
                return { begin, std::errc::invalid_argument };
            }
            if (errno == ERANGE && !_result)
            {
                return { begin + _consumed, std::errc::result_out_of_range };
            }
            value = _result;
            return { begin + _consumed, {} };
        }
    }
}
