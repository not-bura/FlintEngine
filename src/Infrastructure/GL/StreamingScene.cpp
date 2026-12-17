#include "StreamingScene.h"
#include "RenderContext.h"
#include <algorithm>
#include <cmath>
#include <future>
#include <numeric>
#include <limits>
#include <chrono>
#include <stdexcept>
#include <variant>

namespace FlintEngine
{
    namespace
    {
        constexpr ui4 missing = ~ui4{ 0 };
        using Page = std::variant<GeometryPage, std::vector<Color32>>;

        struct Slot
        {
            ui4 m_level = missing;
            ui4 m_wanted = missing;
            ui4 m_failed = missing;
            ui8 m_bytes = 0;
            ui8 m_lastUse = 0;
            MeshHandle m_mesh = MeshHandle::Invalid;
            TextureHandle m_texture = TextureHandle::None;
            bool m_busy = false;
            ui4 m_residentIndex = missing;
        };

        struct Request
        {
            ui4 m_slot;
            ui4 m_level;
            ui8 m_bytes;
            ui8 m_uploadBytes;
        };

        struct Job
        {
            Request m_request;
            std::future<Page> m_result;
        };

        struct Node
        {
            Vector3 m_center;
            float m_radius;
            ui4 m_first;
            ui4 m_end;
            ui4 m_left = missing;
            ui4 m_right = missing;
        };

        struct Visible
        {
            ui4 m_id;
            float m_density;
            float m_diameter;
            Vector3 m_position;
        };

        ui8 Bytes(const GeometryLevel& level)
        {
            return ui8(level.m_vertexCount) * sizeof(Vertex3D) + ui8(level.m_indexCount) * sizeof(ui4);
        }

        ui8 Bytes(const TextureLevel& level)
        {
            return ui8(level.m_width) * level.m_height * sizeof(Color32);
        }

        template <class T> void ValidateLevels(const std::vector<T>& levels)
        {
            ui8 _last = 0;
            for (const auto& level : levels)
            {
                if (Bytes(level) <= _last)
                {
                    throw std::invalid_argument("Streaming levels must grow in byte size");
                }
                _last = Bytes(level);
            }
        }
    }

    struct StreamingScene::State
    {
        RenderContext& m_context;
        StreamSource m_source;
        bool m_mipmaps;

        ui8 ResidentBytes(const TextureLevel& level) const
        {
            return TextureFootprint(level.m_width, level.m_height, m_mipmaps).m_bytes;
        }

        ui8 ResidentBytes(const GeometryLevel& level) const
        {
            return Bytes(level);
        }

        std::vector<Slot> m_slots;
        std::vector<Visible> m_visible;
        std::vector<ui4> m_order;
        std::vector<Node> m_nodes;
        std::vector<ui4> m_residents;
        std::vector<Request> m_requests;
        std::vector<ui4> m_lru;
        ui8 m_frame = 0;
        StreamingStats m_stats;
        std::vector<Job> m_jobs;

        State(RenderContext& context, StreamSource source)
            : m_context(context)
            , m_source(std::move(source))
            , m_mipmaps(context.GetDisplayInfo().m_mipmaps)
            , m_slots(m_source.m_clusters.size() * 2)
        {
            if (m_source.m_clusters.size() > missing / 2)
            {
                throw std::invalid_argument("Too many streaming clusters");
            }

            for (const auto& cluster : m_source.m_clusters)
            {
                if (cluster.m_proxy == MeshHandle::Invalid || !(cluster.m_radius > 0) ||
                    !std::isfinite(cluster.m_radius) || !std::isfinite(cluster.m_center.X) ||
                    !std::isfinite(cluster.m_center.Y) || !std::isfinite(cluster.m_center.Z) ||
                    cluster.m_geometry.empty() || !m_source.m_loadGeometry ||
                    (!cluster.m_texture.empty() && !m_source.m_loadTexture))
                {
                    throw std::invalid_argument("Invalid streaming cluster or loader");
                }

                ValidateLevels(cluster.m_geometry);
                ValidateLevels(cluster.m_texture);
                float _previous = std::numeric_limits<float>::infinity();
                for (const auto& level : cluster.m_geometry)
                {
                    if (!level.m_vertexCount || !level.m_indexCount || level.m_indexCount % 3 ||
                        !(level.m_error >= 0 && level.m_error < _previous))
                    {
                        throw std::invalid_argument("Invalid geometry level");
                    }
                    _previous = level.m_error;
                }

                ui8 _previousSize = 0;
                for (const auto& level : cluster.m_texture)
                {
                    if (!level.m_width || !level.m_height || level.m_width > 65536 || level.m_height > 65536)
                    {
                        throw std::invalid_argument("Invalid texture level");
                    }
                    const auto _size = ResidentBytes(level);
                    if (_size <= _previousSize)
                    {
                        throw std::invalid_argument("Texture levels must grow in resident size");
                    }
                    _previousSize = _size;
                }
            }

            m_residents.reserve(m_slots.size());
            m_order.resize(m_source.m_clusters.size());
            std::iota(m_order.begin(), m_order.end(), 0u);
            if (!m_order.empty())
            {
                BuildNode(0, static_cast<ui4>(m_order.size()));
            }
        }

        ui4 BuildNode(ui4 first, ui4 end)
        {
            auto _lo = m_source.m_clusters[m_order[first]].m_center;
            auto _hi = _lo;
            for (ui4 i = first; i < end; ++i)
            {
                const auto& _p = m_source.m_clusters[m_order[i]].m_center;
                _lo.X = std::min(_lo.X, _p.X);
                _lo.Y = std::min(_lo.Y, _p.Y);
                _lo.Z = std::min(_lo.Z, _p.Z);
                _hi.X = std::max(_hi.X, _p.X);
                _hi.Y = std::max(_hi.Y, _p.Y);
                _hi.Z = std::max(_hi.Z, _p.Z);
            }

            const auto _center = (_lo + _hi) * 0.5f;
            float _radius = 0.f;
            for (ui4 i = first; i < end; ++i)
            {
                const auto& _cluster = m_source.m_clusters[m_order[i]];
                const auto _delta = _cluster.m_center - _center;
                _radius = std::max(_radius, std::hypot(_delta.X, _delta.Y, _delta.Z) + _cluster.m_radius);
            }

            const auto _index = static_cast<ui4>(m_nodes.size());
            m_nodes.push_back({ _center, _radius, first, end });
            if (end - first <= 8)
            {
                return _index;
            }

            // NOTE: Partition indices only. Page loader IDs stay stable after the spatial sort.
            const auto _extent = _hi - _lo;
            const auto _axis = _extent.X >= _extent.Y && _extent.X >= _extent.Z ? &Vector3::X
                               : _extent.Y >= _extent.Z                         ? &Vector3::Y
                                                                                : &Vector3::Z;
            const ui4 _mid = first + (end - first) / 2;
            std::nth_element(
                m_order.begin() + first, m_order.begin() + _mid, m_order.begin() + end, [&](ui4 a, ui4 b)
                { return m_source.m_clusters[a].m_center.*_axis < m_source.m_clusters[b].m_center.*_axis; });
            m_nodes[_index].m_left = BuildNode(first, _mid);
            m_nodes[_index].m_right = BuildNode(_mid, end);
            return _index;
        }

        void Release(Slot& slot)
        {
            if (slot.m_mesh != MeshHandle::Invalid)
            {
                m_context.DestroyMesh(slot.m_mesh);
                slot.m_mesh = MeshHandle::Invalid;
            }
            if (slot.m_texture != TextureHandle::None)
            {
                m_context.DestroyTexture(slot.m_texture);
                slot.m_texture = TextureHandle::None;
            }

            if (slot.m_residentIndex != missing)
            {
                m_residents[slot.m_residentIndex] = m_residents.back();
                m_slots[m_residents.back()].m_residentIndex = slot.m_residentIndex;
                m_residents.pop_back();
                slot.m_residentIndex = missing;
            }

            m_stats.m_residentBytes -= slot.m_bytes;
            slot.m_bytes = 0;
            slot.m_level = missing;
        }

        ~State()
        {
            // NOTE: Finish outstanding reads before their source callbacks are destroyed.
            m_jobs.clear();
            while (!m_residents.empty())
            {
                Release(m_slots[m_residents.back()]);
            }
        }

        void Cull(const Perspective& lens, const Matrix4x4& view, const DisplayInfo& display)
        {
            for (const auto& item : m_visible)
            {
                m_slots[item.m_id * 2].m_wanted = missing;
                m_slots[item.m_id * 2 + 1].m_wanted = missing;
            }
            m_visible.clear();
            m_stats.m_tested = 0;
            const float _tanY = std::tan(lens.m_verticalFov * 0.5f);
            const float _tanX = _tanY * display.m_outputWidth / display.m_outputHeight;
            const float _planeX = std::sqrt(1.f + _tanX * _tanX);
            const float _planeY = std::sqrt(1.f + _tanY * _tanY);
            const float _focal = display.m_sceneHeight / (2.f * _tanY);

            const auto _outside = [&](const Vector3& p, float radius)
            {
                return p.Z + radius < lens.m_near || p.Z - radius > lens.m_far ||
                       std::abs(p.X) > p.Z * _tanX + radius * _planeX || std::abs(p.Y) > p.Z * _tanY + radius * _planeY;
            };

            const auto _visit = [&](auto&& visit, ui4 index) -> void
            {
                const auto& _node = m_nodes[index];
                if (_outside(view.TransformPoint(_node.m_center), _node.m_radius))
                {
                    return;
                }

                if (_node.m_left != missing)
                {
                    visit(visit, _node.m_left);
                    visit(visit, _node.m_right);
                    return;
                }

                for (ui4 i = _node.m_first; i < _node.m_end; ++i)
                {
                    const auto _id = m_order[i];
                    const auto& _cluster = m_source.m_clusters[_id];
                    const auto _p = view.TransformPoint(_cluster.m_center);
                    const float _radius = _cluster.m_radius;
                    ++m_stats.m_tested;
                    if (_outside(_p, _radius))
                    {
                        continue;
                    }

                    const float _density = _focal / std::max(lens.m_near, _p.Z - _radius);
                    m_visible.push_back({ _id, _density, 2.f * _radius * _density, _p });
                }
            };

            if (!m_nodes.empty())
            {
                _visit(_visit, 0);
            }

#ifdef _DEBUG
            const auto _reference =
                std::count_if(m_source.m_clusters.begin(), m_source.m_clusters.end(), [&](const StreamCluster& cluster)
                              { return !_outside(view.TransformPoint(cluster.m_center), cluster.m_radius); });
            if (static_cast<std::size_t>(_reference) != m_visible.size())
            {
                throw std::logic_error("Hierarchy rejected a visible cluster");
            }
#endif

            std::sort(m_visible.begin(), m_visible.end(), [](const Visible& a, const Visible& b)
                      { return a.m_diameter != b.m_diameter ? a.m_diameter > b.m_diameter : a.m_id < b.m_id; });

            m_stats.m_visible = static_cast<ui4>(m_visible.size());
            m_stats.m_culled = static_cast<ui4>(m_source.m_clusters.size() - m_visible.size());
        }

        void Plan(const StreamingSettings& settings)
        {
            m_requests.clear();

            // NOTE: Reserve coverage before refinement so near tiles cannot starve distant ones.
            ui8 _remaining = settings.m_residentBytes;
            for (ui4 level = 0;; ++level)
            {
                bool _advanced = false;
                for (const auto& item : m_visible)
                {
                    const auto& _cluster = m_source.m_clusters[item.m_id];
                    const auto _advance = [&](ui4 slotIndex, const auto& levels, auto needsDetail)
                    {
                        auto& _slot = m_slots[slotIndex];
                        _slot.m_lastUse = m_frame;
                        if (level >= levels.size() || level == _slot.m_failed || (level && _slot.m_wanted != level - 1))
                        {
                            return;
                        }

                        const auto _bytes = ResidentBytes(levels[level]);
                        const auto _delta = _bytes - (level ? ResidentBytes(levels[level - 1]) : 0);
                        if (_delta > _remaining || Bytes(levels[level]) > settings.m_uploadBytes)
                        {
                            return;
                        }

                        // NOTE: Use a lower threshold when retaining a finer resident page.
                        const float _bias = _slot.m_level != missing && _slot.m_level >= level ? 0.85f : 1.f;
                        if (level && !needsDetail(levels[level - 1], _bias))
                        {
                            return;
                        }

                        _slot.m_wanted = level;
                        _remaining -= _delta;
                        _advanced = true;
                    };

                    _advance(2 * item.m_id, _cluster.m_geometry, [&](const GeometryLevel& lod, float bias)
                             { return item.m_density * lod.m_error > settings.m_errorPixels * bias; });
                    _advance(2 * item.m_id + 1, _cluster.m_texture,
                             [&](const TextureLevel& mip, float bias)
                             {
                                 return item.m_diameter * settings.m_texelsPerPixel >
                                        std::max(mip.m_width, mip.m_height) * bias;
                             });
                }

                if (!_advanced)
                {
                    break;
                }
            }

            for (const auto& item : m_visible)
            {
                const auto& _cluster = m_source.m_clusters[item.m_id];
                const auto _enqueue = [&](ui4 slotIndex, const auto& levels)
                {
                    const auto& _slot = m_slots[slotIndex];
                    if (_slot.m_wanted != missing && _slot.m_wanted != _slot.m_level)
                    {
                        const auto& _level = levels[_slot.m_wanted];
                        m_requests.push_back({ slotIndex, _slot.m_wanted, ResidentBytes(_level), Bytes(_level) });
                    }
                };

                _enqueue(2 * item.m_id, _cluster.m_geometry);
                _enqueue(2 * item.m_id + 1, _cluster.m_texture);
            }
        }

        void UpdateCache(const StreamingSettings& settings)
        {
            m_lru.clear();
            if (!m_requests.empty() || m_stats.m_residentBytes > settings.m_residentBytes)
            {
                for (auto i : m_residents)
                {
                    const auto& _slot = m_slots[i];
                    if (_slot.m_bytes && _slot.m_level != _slot.m_wanted)
                    {
                        m_lru.push_back(i);
                    }
                }

                std::sort(m_lru.begin(), m_lru.end(),
                          [&](ui4 a, ui4 b) { return m_slots[a].m_lastUse > m_slots[b].m_lastUse; });
            }

            const auto _makeRoom = [&](ui8 bytes)
            {
                while (m_stats.m_residentBytes > settings.m_residentBytes - bytes)
                {
                    if (m_lru.empty())
                    {
                        throw std::logic_error("Inconsistent streaming plan");
                    }

                    auto& _slot = m_slots[m_lru.back()];
                    m_lru.pop_back();
                    if (_slot.m_bytes && _slot.m_level != _slot.m_wanted)
                    {
                        Release(_slot);
                        ++m_stats.m_evicted;
                    }
                }
            };

            _makeRoom(0);
            for (auto it = m_jobs.begin(); it != m_jobs.end();)
            {
                const auto& _request = it->m_request;
                auto& _slot = m_slots[_request.m_slot];
                const bool _wanted = _slot.m_wanted == _request.m_level;
                if (it->m_result.wait_for(std::chrono::seconds(0)) != std::future_status::ready ||
                    (_wanted && _request.m_uploadBytes > settings.m_uploadBytes - m_stats.m_uploadBytes))
                {
                    ++it;
                    continue;
                }

                _slot.m_busy = false;
                if (_wanted)
                {
                    Page _page;
                    try
                    {
                        _page = it->m_result.get();
                    }
                    catch (const std::exception&)
                    {
                        _slot.m_failed = _request.m_level;
                        ++m_stats.m_failed;
                        it = m_jobs.erase(it);
                        continue;
                    }

                    Release(_slot);
                    _makeRoom(_request.m_bytes);
                    if (const auto* _mesh = std::get_if<GeometryPage>(&_page))
                    {
                        _slot.m_mesh = m_context.CreateMesh(_mesh->m_vertices, _mesh->m_indices);
                    }
                    else
                    {
                        const auto& _level = m_source.m_clusters[_request.m_slot / 2].m_texture[_request.m_level];
                        _slot.m_texture = m_context.CreateTexture(_level.m_width, _level.m_height,
                                                                  std::get<std::vector<Color32>>(_page));
                    }

                    _slot.m_residentIndex = static_cast<ui4>(m_residents.size());
                    m_residents.push_back(_request.m_slot);
                    _slot.m_bytes = _request.m_bytes;
                    _slot.m_level = _request.m_level;
                    m_stats.m_uploadBytes += _request.m_uploadBytes;
                    m_stats.m_residentBytes += _slot.m_bytes;
                }

                it = m_jobs.erase(it);
            }

            for (const auto& request : m_requests)
            {
                if (m_jobs.size() >= settings.m_maxJobs)
                {
                    break;
                }

                auto& _slot = m_slots[request.m_slot];
                if (_slot.m_busy || _slot.m_level == request.m_level || _slot.m_failed == request.m_level)
                {
                    continue;
                }

                m_jobs.push_back(
                    { request, std::async(std::launch::async, [this, request] { return Read(request); }) });
                _slot.m_busy = true;
            }

            m_stats.m_pending = static_cast<ui4>(m_jobs.size());
            for (const auto& request : m_requests)
            {
                const auto& _slot = m_slots[request.m_slot];
                if (!_slot.m_busy && _slot.m_level != request.m_level && _slot.m_failed != request.m_level)
                {
                    ++m_stats.m_pending;
                }
            }
        }

        Page Read(Request request) const
        {
            const auto _id = request.m_slot / 2;
            const auto _level = request.m_level;
            const auto& _cluster = m_source.m_clusters[_id];
            if (request.m_slot % 2)
            {
                auto _pixels = m_source.m_loadTexture(_id, _level);
                if (_pixels.size() * sizeof(Color32) != request.m_uploadBytes)
                {
                    throw std::runtime_error("Unexpected mip size");
                }

                return _pixels;
            }

            auto _mesh = m_source.m_loadGeometry(_id, _level);
            const auto& _info = _cluster.m_geometry[_level];
            if (_mesh.m_vertices.size() != _info.m_vertexCount || _mesh.m_indices.size() != _info.m_indexCount ||
                *std::max_element(_mesh.m_indices.begin(), _mesh.m_indices.end()) >= _info.m_vertexCount)
            {
                throw std::runtime_error("Invalid geometry page");
            }

            return _mesh;
        }

        void Submit(Renderer3D& draw, const Matrix4x4& view)
        {
            for (const auto& item : m_visible)
            {
                const auto& _cluster = m_source.m_clusters[item.m_id];
                const auto& _geometry = m_slots[2 * item.m_id];
                const auto& _texture = m_slots[2 * item.m_id + 1];
                auto _matrix = view;
                _matrix.SetTranslation(item.m_position.X, item.m_position.Y, item.m_position.Z);

                const bool _proxy = _geometry.m_level == missing;
                if (_proxy)
                {
                    ++m_stats.m_proxies;
                }
                else
                {
                    m_stats.m_triangles += _cluster.m_geometry[_geometry.m_level].m_indexCount / 3;
                }

                Material _material;
                _material.m_texture = _texture.m_texture;
                m_stats.m_textured += _texture.m_texture != TextureHandle::None;
                draw.Mesh(_proxy ? _cluster.m_proxy : _geometry.m_mesh, _matrix, _material);
            }
        }
    };

    StreamingScene::StreamingScene(RenderContext& context, StreamSource source)
        : m_state(std::make_unique<State>(context, std::move(source)))
    {
    }

    StreamingScene::~StreamingScene() = default;

    StreamingStats StreamingScene::GetStats() const noexcept
    {
        return m_state->m_stats;
    }

    void StreamingScene::Draw(Renderer3D& draw, const Matrix4x4& view, const StreamingSettings& settings)
    {
        if (!settings.IsValid())
        {
            throw std::invalid_argument("Invalid streaming settings");
        }

        if (!(draw.m_camera.m_verticalFov > 0 && draw.m_camera.m_verticalFov < 3.14159265f &&
              draw.m_camera.m_near > 0 && draw.m_camera.m_far > draw.m_camera.m_near &&
              std::isfinite(draw.m_camera.m_far)))
        {
            throw std::invalid_argument("Invalid streaming camera");
        }

        auto& _state = *m_state;
        const auto _display = _state.m_context.GetDisplayInfo();
        if (!_display.m_sceneHeight || !_display.m_outputHeight)
        {
            return;
        }

        ++_state.m_frame;
        _state.m_stats.m_uploadBytes = 0;
        _state.m_stats.m_triangles = 0;
        _state.m_stats.m_proxies = 0;
        _state.m_stats.m_textured = 0;
        _state.Cull(draw.m_camera, view, _display);
        _state.Plan(settings);
        _state.UpdateCache(settings);
        if (_state.m_stats.m_residentBytes > settings.m_residentBytes ||
            _state.m_stats.m_uploadBytes > settings.m_uploadBytes)
        {
            throw std::logic_error("Streaming budget exceeded");
        }

        _state.Submit(draw, view);
    }
}
