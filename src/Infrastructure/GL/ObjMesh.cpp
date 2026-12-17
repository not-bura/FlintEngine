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
        using Corner = std::array<size_t, 3>;

        size_t Index(std::string_view token, size_t count)
        {
            si4 _value{};
            const auto* _end = token.data() + token.size();
            const auto _result = std::from_chars(token.data(), _end, _value);
            const si8 _index = _value < 0 ? si8(count) + _value : si8(_value) - 1;
            if (_result.ec != std::errc{} || _result.ptr != _end || _index < 0 || size_t(_index) >= count)
            {
                throw std::runtime_error("Invalid OBJ index");
            }
            return size_t(_index);
        }

        Corner ParseCorner(std::string_view token, size_t positions, size_t uv, size_t normals)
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

        float Scalar(std::istream& input)
        {
            float _value{};
            if (!(input >> _value) || !std::isfinite(_value))
            {
                throw std::runtime_error("Invalid OBJ coordinate");
            }
            return _value;
        }
    }

    ObjMesh LoadObj(const std::filesystem::path& path)
    {
        std::ifstream _file(path);
        if (!_file)
        {
            throw std::runtime_error("Cannot open OBJ mesh");
        }

        ObjMesh _mesh;
        std::vector<Vector3> _positions;
        std::vector<Vector3> _normals;
        std::vector<std::array<float, 2>> _uv;
        std::vector<Vector3> _sums;
        std::map<Corner, ui4> _lookup;
        std::vector<Corner> _face;
        std::string _line;
        while (std::getline(_file, _line))
        {
            std::istringstream _input(_line.substr(0, _line.find('#')));
            _input.imbue(std::locale::classic());
            std::string _kind;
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
            for (std::string token; _input >> token;)
            {
                _face.push_back(ParseCorner(token, _positions.size(), _uv.size(), _normals.size()));
            }
            if (_face.size() < 3)
            {
                throw std::runtime_error("Incomplete OBJ face");
            }

            // NOTE: Accumulate area-weighted normals by position across UV seams.
            _sums.resize(_positions.size());
            for (size_t i = 2; i < _face.size(); ++i)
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
                    const auto [_entry, _added] = _lookup.try_emplace(corner, ui4(_mesh.m_vertices.size()));
                    if (_added)
                    {
                        Vertex3D _vertex{ _positions[_p], { 1.f, 1.f, 1.f, 1.f } };
                        if (corner[1] != SIZE_MAX)
                        {
                            _vertex.m_u = _uv[corner[1]][0];
                            _vertex.m_v = _uv[corner[1]][1];
                        }
                        _mesh.m_vertices.push_back(_vertex);
                    }
                    _mesh.m_indices.push_back(_entry->second);
                }
            }
        }

        if (_mesh.m_indices.empty() || _file.bad())
        {
            throw std::runtime_error("Cannot read OBJ triangles");
        }
        for (const auto& [corner, index] : _lookup)
        {
            const auto& _n = corner[2] == SIZE_MAX ? _sums[corner[0]] : _normals[corner[2]];
            const float _length = std::hypot(_n.X, _n.Y, _n.Z);
            if (_length > 0 && std::isfinite(_length))
            {
                _mesh.m_vertices[index].m_normal = _n / _length;
            }
        }
        return _mesh;
    }
}
