#pragma once
#include "Domain/Std/Errors.h"
#include "Domain/Std/Text.h"

#include <cerrno>
#include <charconv>
#include <cstdlib>
#include <string>

namespace FlintEngine::Script
{
    template<class T>
    FlintStd::from_chars_result ParseFloat(const char* begin, const char* end, T& value)
    {
        if constexpr (requires { FlintStd::from_chars(begin, end, value); })
        {
            return FlintStd::from_chars(begin, end, value);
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
                return { begin, FlintStd::errc::invalid_argument };
            }
            const FlintStd::string _number(begin, _stop);
            char* _tail{};
            errno = 0;
            const auto _result = FlintStd::strtof(_number.c_str(), &_tail);
            const auto _consumed = _tail - _number.c_str();
            if (!_consumed)
            {
                return { begin, FlintStd::errc::invalid_argument };
            }
            if (errno == ERANGE && !_result)
            {
                return { begin + _consumed, FlintStd::errc::result_out_of_range };
            }
            value = _result;
            return { begin + _consumed, {} };
        }
    }
}
