#include "Domain/Std/Algorithm.h"
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "ComponentCatalog.h"
#include "Infrastructure/IO/ToolAssets.h"
#include "Infrastructure/IO/TextFile.h"
#include "Domain/Scene/SceneData.h"
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace FlintEngine::Editor
{
    FlintEngine::List<CustomProperty> LoadComponents(const Path& directory)
    {
        FlintEngine::List<CustomProperty> _result;
        if (!FlintStd::filesystem::exists(directory.Native()))
        {
            return _result;
        }
        FlintEngine::List<std::filesystem::path> _files;
        for (const auto& file : FlintStd::filesystem::directory_iterator(directory.Native()))
        {
            if (!file.is_regular_file() || file.path().extension() != ".component")
            {
                continue;
            }
            _files.push_back(file.path());
        }
        FlintStd::ranges::sort(_files);
        for (const auto& file : _files)
        {
            const auto _path = Path::FromNative(file);
            const auto _type = _path.Stem();
            if (!Runtime::SceneData::ValidName(_type) || _type == "Transform")
            {
                throw FlintStd::runtime_error(("Invalid component name: " + UTF8String(_type.View())).c_str());
            }
            const auto _text = IO::ReadText(_path);
            FlintStd::istringstream _lines{ FlintStd::NativeString(_text.View()) };
            UTF8String _line;
            const auto _start = _result.size();
            ui4 _number = 0;
            while (FlintStd::getline(_lines, _line))
            {
                ++_number;
                FlintStd::istringstream _fields(FlintStd::NativeString(_line));
                _fields.imbue(FlintStd::locale::classic());
                UTF8String _key, _kind, _label, _extra;
                if (!(_fields >> _key) || _key.starts_with('#'))
                {
                    continue;
                }
                double _value{}, _min{}, _max{};
                if (!(_fields >> _kind >> _value >> _min >> _max >> FlintStd::quoted(_label)) ||
                    _fields >> _extra || _result.size() - _start >= 256 ||
                    FlintStd::any_of(_result.begin() + _start, _result.end(), [&](const auto& item)
                    {
                        return item.initial.key == _key;
                    }) ||
                    !Runtime::SceneData::ValidName(UTF8Text(_key)) || !Runtime::SceneData::ValidName(UTF8Text(_label)) ||
                    (_kind != "bool" && _kind != "float" && _kind != "int") ||
                    (_kind == "bool" && (_min != 0 || _max != 1)) ||
                    _min < -10000000 || _max > 10000000 || _value < _min || _value > _max ||
                    (_kind != "float" && (FlintStd::trunc(_min) != _min || FlintStd::trunc(_max) != _max || FlintStd::trunc(_value) != _value)))
                {
                    const auto _name = _path.ToUTF8();
                    throw FlintStd::runtime_error((UTF8String(_name.View()) + ":" + FlintStd::to_string(_number) + ": invalid property").c_str());
                }
                _result.push_back({ { _type, UTF8Text(_key), static_cast<sf4>(_value) }, UTF8Text(_kind),
                                    UTF8Text(_label), static_cast<sf4>(_min), static_cast<sf4>(_max) });
            }
        }
        return _result;
    }

    Span<const CustomProperty> Components()
    {
        static const auto _fields = LoadComponents(IO::AssetDirectory(IO::ToolAsset::Component));
        return _fields;
    }
}
