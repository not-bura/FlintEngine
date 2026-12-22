#include "Domain/Type.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "ObjMesh.h"
#include <array>
#include <charconv>
#include <fstream>
#include <map>
#include <sstream>

namespace FlintEngine
{
    namespace
    {
        using Corner = FlintEngine::Array<::size, 3>;

        ::size Index(FlintStd::string_view token, ::size count)
        {
            si4 _value{};
            const auto* _end = token.data() + token.size();
            const auto _result = FlintStd::from_chars(token.data(), _end, _value);
            const si8 _index = _value < 0 ? si8(count) + _value : si8(_value) - 1;
            if (_result.ec != FlintStd::errc{} || _result.ptr != _end || _index < 0 || ::size(_index) >= count)
            {
                throw FlintStd::runtime_error("Invalid OBJ index");
            }
            return ::size(_index);
        }

        Corner ParseCorner(FlintStd::string_view token, ::size positions, ::size uv, ::size normals)
        {
            const auto _slash = token.find('/');
            Corner _corner{ Index(token.substr(0, _slash), positions), SIZE_MAX, SIZE_MAX };
            if (_slash != token.npos)
            {
                token.remove_prefix(_slash + 1);
                const auto _next = token.find('/');
                if (_next != 0)
                {
                    _corner[1] = Index(token.substr(0, _next), uv);
                }
                if (_next != token.npos)
                {
                    _corner[2] = Index(token.substr(_next + 1), normals);
                }
            }
            return _corner;
        }

        float Scalar(FlintStd::istream& input)
        {
            float _value{};
            if (!(input >> _value) || !FlintStd::isfinite(_value))
            {
                throw FlintStd::runtime_error("Invalid OBJ coordinate");
            }
            return _value;
        }
    }

    ObjMesh LoadObj(const FlintStd::filesystem::path& path)
    {
        FlintStd::ifstream _file(path);
        if (!_file)
        {
            throw FlintStd::runtime_error("Cannot open OBJ mesh");
        }

        ObjMesh _mesh;
        FlintEngine::List<Vector3> _positions;
        FlintEngine::List<Vector3> _normals;
        FlintEngine::List<FlintEngine::Array<float, 2>> _uv;
        FlintEngine::List<Vector3> _sums;
        FlintStd::map<Corner, ui4> _lookup;
        FlintEngine::List<Corner> _face;
        FlintStd::string _line;
        while (FlintStd::getline(_file, _line))
        {
            FlintStd::istringstream _input(FlintStd::NativeString(_line.substr(0, _line.find('#'))));
            _input.imbue(FlintStd::locale::classic());
            FlintStd::string _kind;
            _input >> _kind;
            if (_kind == "v" || _kind == "vn")
            {
                auto& _values = _kind == "v" ? _positions : _normals;
                _values.push_back({ Scalar(_input), Scalar(_input), Scalar(_input) });
                continue;
            }
            if (_kind == "vt")
            {
                _uv.push_back({ Scalar(_input), 1.f - Scalar(_input) });
                continue;
            }
            if (_kind != "f")
            {
                continue;
            }

            _face.clear();
            for (FlintStd::string token; _input >> token;)
            {
                _face.push_back(ParseCorner(token, _positions.size(), _uv.size(), _normals.size()));
            }
            if (_face.size() < 3)
            {
                throw FlintStd::runtime_error("Incomplete OBJ face");
            }

            // NOTE: Accumulate area-weighted normals by position across UV seams.
            _sums.resize(_positions.size());
            for (::size i = 2; i < _face.size(); ++i)
            {
                const auto _a = _positions[_face[0][0]];
                const auto _u = _positions[_face[i - 1][0]] - _a;
                const auto _v = _positions[_face[i][0]] - _a;
                const Vector3 _cross{ _u.Y * _v.Z - _u.Z * _v.Y, _u.Z * _v.X - _u.X * _v.Z,
                                      _u.X * _v.Y - _u.Y * _v.X };
                for (auto corner : { _face[0], _face[i - 1], _face[i] })
                {
                    const auto _p = corner[0];
                    _sums[_p] = _sums[_p] + _cross;
                    const auto [_entry, _added] = _lookup.try_emplace(corner, ui4(_mesh.vertices.size()));
                    if (_added)
                    {
                        Vertex3D _vertex{ _positions[_p], { 1.f, 1.f, 1.f, 1.f } };
                        if (corner[1] != SIZE_MAX)
                        {
                            _vertex.u = _uv[corner[1]][0];
                            _vertex.v = _uv[corner[1]][1];
                        }
                        _mesh.vertices.push_back(_vertex);
                    }
                    _mesh.indices.push_back(_entry->second);
                }
            }
        }

        if (_mesh.indices.empty() || _file.bad())
        {
            throw FlintStd::runtime_error("Cannot read OBJ triangles");
        }
        for (const auto& [corner, index] : _lookup)
        {
            const auto& _n = corner[2] == SIZE_MAX ? _sums[corner[0]] : _normals[corner[2]];
            const float _length = FlintStd::hypot(_n.X, _n.Y, _n.Z);
            if (_length > 0 && FlintStd::isfinite(_length))
            {
                _mesh.vertices[index].normal = _n / _length;
            }
        }
        return _mesh;
    }
}
