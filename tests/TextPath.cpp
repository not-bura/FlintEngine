#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Format.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "Domain/IO/Path.h"
#include "Domain/UTF8/UTF8.h"
#include <type_traits>
#include <stdexcept>

using namespace FlintEngine;

static_assert(UTF8String().empty() && UTF8String().ByteLength() == 0);
static_assert(*UTF8String().data() == u8'\0');
static_assert(UTF8Text().Empty());
static_assert([] {
    constexpr UTF8Memory TEXT(u8"あ");
    return TEXT.end() - TEXT.begin() == 3;
}());

static_assert(FlintStd::same_as<UTF8String::value_type, UTF8Char>);
static_assert(FlintStd::same_as<decltype(UTF8String().data()), UTF8Byte*>);
static_assert(FlintStd::same_as<decltype(UTF8String()[0]), UTF8Char>);
static_assert(FlintStd::same_as<decltype(UTF8StringView()[0]), UTF8Char>);
static_assert(FlintStd::same_as<decltype(*UTF8StringView().begin()), UTF8Char>);
static_assert(UTF8StringView("あいう")[1] == U'い');
static_assert(UTF8StringView("aaab").find("aab") == 1);
static_assert(UTF8StringView("ab").find("", 2) == 2);
static_assert(UTF8StringView("ab").find("", 3) == UTF8StringView::NPOS);
static_assert(UTF8StringView(" \t ").find_last_not_of(" \t") == UTF8StringView::NPOS);
static_assert(UTF8StringView("abc", 2).substr(1, 10) == "b");
static_assert(!FlintStd::is_convertible_v<UTF8String, UTF8Text>);
static_assert(!FlintStd::is_convertible_v<UTF8Text, UTF8StringView>);
static_assert(!FlintStd::is_convertible_v<std::filesystem::path, Path>);
static_assert(!FlintStd::is_convertible_v<Path, std::filesystem::path>);
static_assert(!FlintStd::is_convertible_v<UTF8Text, Path>);
static_assert(!FlintStd::is_convertible_v<Path, UTF8Text>);

int main()
{
    const UTF8Memory _narrow("あいう");
    const UTF8Memory _utf8(u8"あいう");
    const UTF8Memory _prefix("あいう", 6);
    if (_narrow.end() - _narrow.begin() != 9 || _utf8.end() - _utf8.begin() != 9 ||
        _prefix.end() - _prefix.begin() != 6 || _prefix[1] != U'い')
    {
        return 101;
    }

    UTF8String _kana("あいう");
    UTF8String _appended;
    _appended.push_back(U'い');
    _appended.AppendByte(u8'A');
    if (_appended != "いA" || _kana.find(_kana[1]) != 3)
    {
        return 16;
    }
    if (_kana[1] != U'い' || _kana.Length() != 3 || _kana.ByteLength() != 9 ||
        _kana.ByteAt(1) != 0x81 || _kana.View().ByteAt(3) != 0xe3)
    {
        return 12;
    }
    FlintStd::ostringstream _character;
    _character << _kana[1];
    _kana.Set(1, U'🔥');
    if (_kana != "あ🔥う" || _kana.Length() != 3 || _kana.ByteLength() != 10 ||
        FlintStd::FromNativeString(_character.str()) != "い" || FlintStd::format("{}", _kana[1]) != "🔥")
    {
        return 13;
    }
    _kana.Set(1, U'A');
    _kana.pop_back();
    if (_kana != "あA" || _kana.back() != U'A')
    {
        return 14;
    }
    try
    {
        (void)_kana[2];
        return 15;
    }
    catch (const FlintStd::out_of_range&)
    {
    }

    const UTF8StringView _units(u8"Aé火🔥");
    UTF8String _owned;
    for (const auto _unit : _units)
    {
        _owned.push_back(_unit);
    }
    if (_owned.Length() != 4 || _owned.ByteLength() != 10 || _owned != _units || _owned[0].GetSize() != 1 ||
        _owned[1].GetSize() != 2 || _owned[2].GetSize() != 3 || _owned[3].GetSize() != 4 || _owned.data()[10] != 0)
    {
        return 10;
    }
    const auto _lead = _owned[3];
    _owned.reserve(128);
    _owned.Set(0, U'B');
    if (_lead != U'🔥' || _owned.ByteAt(6) != 0xf0 || UTF8Text(_owned) != "Bé火🔥" ||
        FlintStd::format("{}", _owned.front()) != "B")
    {
        return 11;
    }

    const char _slice[]{ 'A', 0, 'B', 'C' };
    UTF8String _bytes(_slice, 3);
    if (_bytes.size() != 3 || _bytes.find('B') != 2 || _bytes.c_str()[3] || _bytes == "A")
    {
        return 4;
    }
    _bytes.append(_bytes.View());
    if (_bytes != UTF8StringView("A\0BA\0B", 6) || _bytes.c_str()[6])
    {
        return 5;
    }
    const auto _native = FlintStd::NativeString(_bytes);
    if (FlintStd::FromNativeString(_native) != _bytes)
    {
        return 9;
    }
    UTF8String _text("abcd");
    _text.replace(1, 2, _text, 0, 3);
    _text.insert(0, _text.View().substr(2, 2));
    _text.erase(2, 1);
    if (_text != "bcabcd" || _text.c_str()[6])
    {
        return 6;
    }
    auto _copy = _text;
    _text.resize(2);
    _text.resize(4, '!');
    auto _moved = FlintStd::move(_text);
    if (_copy != "bcabcd" || _moved != "bc!!" || !_text.empty() || *_text.c_str())
    {
        return 7;
    }
    const UTF8String _quoted("a \"b\" \\ 🍎");
    FlintStd::ostringstream _out;
    _out << FlintStd::quoted(_quoted.View());
    FlintStd::istringstream _in(_out.str());
    UTF8String _read;
    if (!(_in >> FlintStd::quoted(_read)) || _read != _quoted ||
        FlintStd::format("[{}] {}", _read, _moved.View()) != "[a \"b\" \\ 🍎] bc!!")
    {
        return 8;
    }

    UTF8String _source = "シーン🎬.flint";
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
        catch (const FlintStd::runtime_error&)
        {
            continue;
        }
    }
    try
    {
        Path::FromUTF8(UTF8Text(UTF8String("a\0b", 3)));
        return 3;
    }
    catch (const FlintStd::invalid_argument&)
    {
        return 0;
    }
}
