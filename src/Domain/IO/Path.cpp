#include "Path.h"
#include <stdexcept>

namespace FlintEngine
{
    static Utf8Text Bytes(const std::u8string& value)
    {
        return Utf8Text(std::string(reinterpret_cast<const char*>(value.data()), value.size()));
    }

    Path::Path(std::filesystem::path value)
        : m_value(std::move(value))
    {
        if (m_value.native().find(std::filesystem::path::value_type{}) != std::filesystem::path::string_type::npos)
        {
            throw std::invalid_argument("Embedded null in path");
        }
    }

    Path Path::FromNative(std::filesystem::path value)
    {
        return Path(std::move(value));
    }

    Path Path::FromUtf8(const Utf8Text& text)
    {
        const auto _bytes = text.View();
        return Path(std::u8string(_bytes.begin(), _bytes.end()));
    }

    Path Path::Parent() const
    {
        return Path(m_value.parent_path());
    }

    Path Path::Join(const Utf8Text& child) const
    {
        const auto _child = FromUtf8(child);
        if (_child.m_value.has_root_path())
        {
            throw std::invalid_argument("Expected a relative path");
        }
        return Path(m_value / _child.m_value);
    }

    Path Path::RelativeIfInside(const Path& root) const
    {
        const auto _relative = m_value.lexically_normal().lexically_relative(root.m_value.lexically_normal());
        return !_relative.empty() && *_relative.begin() != ".." ? Path(_relative) : *this;
    }

    Utf8Text Path::Stem() const
    {
        return Bytes(m_value.stem().u8string());
    }

    Utf8Text Path::ToUtf8() const
    {
        return Bytes(m_value.u8string());
    }

    Utf8Text Path::GenericUtf8() const
    {
        return Bytes(m_value.generic_u8string());
    }
}
