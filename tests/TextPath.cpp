#include "Domain/IO/Path.h"
#include <type_traits>
#include <stdexcept>

using namespace FlintEngine;

static_assert(!std::is_convertible_v<std::string, UTF8Text>);
static_assert(!std::is_convertible_v<UTF8Text, std::string_view>);
static_assert(!std::is_convertible_v<std::filesystem::path, Path>);
static_assert(!std::is_convertible_v<Path, std::filesystem::path>);
static_assert(!std::is_convertible_v<UTF8Text, Path>);
static_assert(!std::is_convertible_v<Path, UTF8Text>);

int main()
{
    std::string _source = "シーン🎬.flint";
    const UTF8Text _name(_source);
    _source.clear();
    const auto _file = Path::FromUTF8(_name);
    if (_file.Stem() != "シーン🎬" || _file.ToUTF8() != _name)
    {
        return 1;
    }
    for (const auto* bytes : { "\xc0\x80", "\xe3\x81", "\xed\xa0\x80", "\xf4\x90\x80\x80", "\xe3\x41\x80" })
    {
        try
        {
            const UTF8Text _invalid(bytes);
            return 2;
        }
        catch (const std::runtime_error&)
        {
            continue;
        }
    }
    try
    {
        Path::FromUTF8(UTF8Text(std::string("a\0b", 3)));
        return 3;
    }
    catch (const std::invalid_argument&)
    {
        return 0;
    }
}
