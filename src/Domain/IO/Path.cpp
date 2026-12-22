#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Text.h"

#include "Path.h"
#include <stdexcept>

namespace FlintEngine
{
    static UTF8Text Bytes(const FlintStd::u8string& value)
    {
        return UTF8Text(FlintStd::string(reinterpret_cast<const char*>(value.data()), value.size()));
    }

    Path::Path(FlintStd::filesystem::path value)
        : m_value(FlintStd::move(value))
    {
        if (m_value.native().find(FlintStd::filesystem::path::value_type{}) != FlintStd::filesystem::path::string_type::npos)
        {
            throw FlintStd::invalid_argument("Embedded null in path");
        }
    }

    Path Path::FromNative(FlintStd::filesystem::path value)
    {
        return Path(FlintStd::move(value));
    }

    Path Path::FromUTF8(const UTF8Text& text)
    {
        const auto _bytes = text.View();
        FlintStd::u8string _native;
        _native.reserve(_bytes.ByteLength());
        for (::size i = 0; i < _bytes.ByteLength(); ++i)
        {
            _native.push_back(_bytes.ByteAt(i));
        }
        return Path(_native);
    }

    Path Path::Parent() const
    {
        return Path(m_value.parent_path());
    }

    Path Path::Join(const UTF8Text& child) const
    {
        const auto _child = FromUTF8(child);
        if (_child.m_value.has_root_path())
        {
            throw FlintStd::invalid_argument("Expected a relative path");
        }
        return Path(m_value / _child.m_value);
    }

    Path Path::RelativeIfInside(const Path& root) const
    {
        const auto _relative = m_value.lexically_normal().lexically_relative(root.m_value.lexically_normal());
        return !_relative.empty() && *_relative.begin() != ".." ? Path(_relative) : *this;
    }

    UTF8Text Path::Stem() const
    {
        return Bytes(m_value.stem().u8string());
    }

    UTF8Text Path::ToUTF8() const
    {
        return Bytes(m_value.u8string());
    }

    UTF8Text Path::GenericUTF8() const
    {
        return Bytes(m_value.generic_u8string());
    }
}
