#include "ComponentCatalog.h"
#include "Infrastructure/IO/ToolAssets.h"
#include "Infrastructure/IO/TextFile.h"
#include "Runtime/SceneData.h"
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace FlintEngine::Editor
{
    std::vector<CustomProperty> LoadComponents(const Path& directory)
    {
        std::vector<CustomProperty> _result;
        if (!std::filesystem::exists(directory.Native()))
        {
            return _result;
        }
        std::vector<std::filesystem::path> _files;
        for (const auto& file : std::filesystem::directory_iterator(directory.Native()))
        {
            if (!file.is_regular_file() || file.path().extension() != ".component")
            {
                continue;
            }
            _files.push_back(file.path());
        }
        std::ranges::sort(_files);
        for (const auto& file : _files)
        {
            const auto _path = Path::FromNative(file);
            const auto _type = _path.Stem();
            if (!Runtime::SceneData::ValidName(_type) || _type == "Transform")
            {
                throw std::runtime_error("Invalid component name: " + std::string(_type.View()));
            }
            const auto _text = IO::ReadText(_path);
            std::istringstream _lines{ std::string(_text.View()) };
            std::string _line;
            const auto _start = _result.size();
            ui4 _number = 0;
            while (std::getline(_lines, _line))
            {
                ++_number;
                std::istringstream _fields(_line);
                _fields.imbue(std::locale::classic());
                std::string _key, _kind, _label, _extra;
                if (!(_fields >> _key) || _key.starts_with('#'))
                {
                    continue;
                }
                double _value{}, _min{}, _max{};
                if (!(_fields >> _kind >> _value >> _min >> _max >> std::quoted(_label)) ||
                    _fields >> _extra || _result.size() - _start >= 256 ||
                    std::any_of(_result.begin() + _start, _result.end(), [&](const auto& item)
                    {
                        return item.initial.key == _key;
                    }) ||
                    !Runtime::SceneData::ValidName(UTF8Text(_key)) || !Runtime::SceneData::ValidName(UTF8Text(_label)) ||
                    (_kind != "bool" && _kind != "float" && _kind != "int") ||
                    (_kind == "bool" && (_min != 0 || _max != 1)) ||
                    _min < -10000000 || _max > 10000000 || _value < _min || _value > _max ||
                    (_kind != "float" && (std::trunc(_min) != _min || std::trunc(_max) != _max || std::trunc(_value) != _value)))
                {
                    const auto _name = _path.ToUTF8();
                    throw std::runtime_error(std::string(_name.View()) + ":" + std::to_string(_number) + ": invalid property");
                }
                _result.push_back({ { _type, UTF8Text(_key), static_cast<sf4>(_value) }, UTF8Text(_kind),
                                    UTF8Text(_label), static_cast<sf4>(_min), static_cast<sf4>(_max) });
            }
        }
        return _result;
    }

    std::span<const CustomProperty> Components()
    {
        static const auto _fields = LoadComponents(IO::AssetDirectory(IO::ToolAsset::Component));
        return _fields;
    }
}
