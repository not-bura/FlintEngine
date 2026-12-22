#pragma once

#include "Domain/Std/Containers.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Values.h"

#include "Type.h"
#include <array>
#include <charconv>
#include <compare>
#include <optional>
#include <string>
#include <string_view>

namespace FlintEngine
{
    class Version
    {
    public:
        using Bytes = FlintEngine::Array<ui1, 8>;

        constexpr Version(ui2 major, ui2 minor, ui4 patch) noexcept
            : m_value((ui8(major) << 48) | (ui8(minor) << 32) | patch)
        {
        }

        constexpr ui2 Major() const noexcept
        {
            return static_cast<ui2>(m_value >> 48);
        }
        constexpr ui2 Minor() const noexcept
        {
            return static_cast<ui2>(m_value >> 32);
        }
        constexpr ui4 Patch() const noexcept
        {
            return static_cast<ui4>(m_value);
        }
        constexpr ui8 Value() const noexcept
        {
            return m_value;
        }
        constexpr auto operator<=>(const Version&) const = default;

        constexpr Bytes LittleEndian() const noexcept
        {
            Bytes _bytes{};
            for (ui4 i = 0; i < _bytes.size(); ++i)
            {
                _bytes[i] = static_cast<ui1>(m_value >> (8 * i));
            }
            return _bytes;
        }

        static constexpr Version FromLittleEndian(const Bytes& bytes) noexcept
        {
            ui8 _value = 0;
            for (ui4 i = 0; i < bytes.size(); ++i)
            {
                _value |= ui8(bytes[i]) << (8 * i);
            }
            return Version(_value);
        }

        FlintStd::string ToString() const
        {
            return FlintStd::to_string(Major()) + "." + FlintStd::to_string(Minor()) + "." + FlintStd::to_string(Patch());
        }

        static FlintStd::optional<Version> Parse(FlintStd::string_view text)
        {
            const auto _read = [&](auto& part, bool last)
            {
                if (text.empty())
                {
                    return false;
                }
                const auto* _end = text.data() + text.size();
                const auto _result = FlintStd::from_chars(text.data(), _end, part);
                if (_result.ec != FlintStd::errc{})
                {
                    return false;
                }
                if (last)
                {
                    return _result.ptr == _end;
                }
                if (_result.ptr == _end || *_result.ptr != '.')
                {
                    return false;
                }
                text.remove_prefix(_result.ptr - text.data() + 1);
                return true;
            };
            ui2 _major{}, _minor{};
            ui4 _patch{};
            if (!_read(_major, false) || !_read(_minor, false) || !_read(_patch, true))
            {
                return FlintStd::nullopt;
            }
            return Version{ _major, _minor, _patch };
        }

    private:
        explicit constexpr Version(ui8 value) noexcept
            : m_value(value)
        {
        }
        ui8 m_value;
    };

    static_assert(sizeof(Version) == 8);
// Native exports also need these components as C identifier tokens.
#define FLINT_NATIVE_MAJOR 0
#define FLINT_NATIVE_MINOR 1
#define FLINT_NATIVE_PATCH 0
    inline constexpr Version NativeVersion{ FLINT_NATIVE_MAJOR, FLINT_NATIVE_MINOR, FLINT_NATIVE_PATCH };
    inline constexpr Version EngineVersion{ 0, 1, 0 };
    inline constexpr Version ScriptVersion{ 0, 1, 0 };
    inline constexpr Version AssemblyVersion{ 0, 1, 0 };
    inline constexpr Version ProjectVersion{ 0, 1, 0 };
    inline constexpr Version SceneReportVersion{ 0, 1, 0 };
    inline constexpr Version ShortcutsVersion{ 0, 1, 0 };
    inline constexpr Version ShortcutUserVersion{ 0, 1, 0 };
}
