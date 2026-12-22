#include "Domain/Type.h"
#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Thread.h"
#include "Domain/Std/Time.h"
#include "Domain/Std/Values.h"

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
        using Page = FlintStd::variant<GeometryPage, FlintEngine::List<Color32>>;

        struct Slot
        {
            ui4 level = missing;
            ui4 wanted = missing;
            ui4 failed = missing;
            ui8 bytes = 0;
            ui8 lastUse = 0;
            MeshHandle mesh = MeshHandle::Invalid;
            TextureHandle texture = TextureHandle::None;
            bool busy = false;
            ui4 residentIndex = missing;
        };

        struct Request
        {
            ui4 slot;
            ui4 level;
            ui8 bytes;
            ui8 uploadBytes;
        };

        struct Job
        {
            Request request;
            FlintStd::future<Page> result;
        };

        struct Node
        {
            Vector3 center;
            float radius;
            ui4 first;
            ui4 end;
            ui4 left = missing;
            ui4 right = missing;
        };

        struct Visible
        {
            ui4 id;
            float density;
            float diameter;
            Vector3 position;
        };

        ui8 Bytes(const GeometryLevel& level)
        {
            return ui8(level.vertexCount) * sizeof(Vertex3D) + ui8(level.indexCount) * sizeof(ui4);
        }

        ui8 Bytes(const TextureLevel& level)
        {
            return ui8(level.width) * level.height * sizeof(Color32);
        }

        template <class T> void ValidateLevels(const FlintEngine::List<T>& levels)
        {
            ui8 _last = 0;
            for (const auto& level : levels)
            {
                if (Bytes(level) <= _last)
                {
                    throw FlintStd::invalid_argument("Streaming levels must grow in byte size");
                }
                _last = Bytes(level);
            }
        }
    }

    struct StreamingScene::State
    {
        RenderContext& context;
        StreamSource source;
        bool mipmaps;

        ui8 ResidentBytes(const TextureLevel& level) const
        {
            return TextureFootprint(level.width, level.height, mipmaps).bytes;
        }

        ui8 ResidentBytes(const GeometryLevel& level) const
        {
            return Bytes(level);
        }

        FlintEngine::List<Slot> slots;
        FlintEngine::List<Visible> visible;
        FlintEngine::List<ui4> order;
        FlintEngine::List<Node> nodes;
        FlintEngine::List<ui4> residents;
        FlintEngine::List<Request> requests;
        FlintEngine::List<ui4> lru;
        ui8 frame = 0;
        StreamingStats stats;
        FlintEngine::List<Job> jobs;

        State(RenderContext& context, StreamSource input)
            : context(context)
            , source(FlintStd::move(input))
            , mipmaps(context.GetDisplayInfo().mipmaps)
            , slots(FlintEngine::List<Slot>::WithSize(source.clusters.size() * 2))
        {
            if (source.clusters.size() > missing / 2)
            {
                throw FlintStd::invalid_argument("Too many streaming clusters");
            }

            for (const auto& cluster : source.clusters)
            {
                if (cluster.proxy == MeshHandle::Invalid || !(cluster.radius > 0) ||
                    !FlintStd::isfinite(cluster.radius) || !FlintStd::isfinite(cluster.center.X) ||
                    !FlintStd::isfinite(cluster.center.Y) || !FlintStd::isfinite(cluster.center.Z) ||
                    cluster.geometry.empty() || !source.loadGeometry ||
                    (!cluster.texture.empty() && !source.loadTexture))
                {
                    throw FlintStd::invalid_argument("Invalid streaming cluster or loader");
                }

                ValidateLevels(cluster.geometry);
                ValidateLevels(cluster.texture);
                float _previous = FlintStd::numeric_limits<float>::infinity();
                for (const auto& level : cluster.geometry)
                {
                    if (!level.vertexCount || !level.indexCount || level.indexCount % 3 ||
                        !(level.error >= 0 && level.error < _previous))
                    {
                        throw FlintStd::invalid_argument("Invalid geometry level");
                    }
                    _previous = level.error;
                }

                ui8 _previousSize = 0;
                for (const auto& level : cluster.texture)
                {
                    if (!level.width || !level.height || level.width > 65536 || level.height > 65536)
                    {
                        throw FlintStd::invalid_argument("Invalid texture level");
                    }
                    const auto _size = ResidentBytes(level);
                    if (_size <= _previousSize)
                    {
                        throw FlintStd::invalid_argument("Texture levels must grow in resident size");
                    }
                    _previousSize = _size;
                }
            }

            residents.reserve(slots.size());
            order.resize(source.clusters.size());
            FlintStd::iota(order.begin(), order.end(), 0u);
            if (!order.empty())
            {
                BuildNode(0, static_cast<ui4>(order.size()));
            }
        }

        ui4 BuildNode(ui4 first, ui4 end)
        {
            auto _lo = source.clusters[order[first]].center;
            auto _hi = _lo;
            for (ui4 i = first; i < end; ++i)
            {
                const auto& _p = source.clusters[order[i]].center;
                _lo.X = FlintStd::min(_lo.X, _p.X);
                _lo.Y = FlintStd::min(_lo.Y, _p.Y);
                _lo.Z = FlintStd::min(_lo.Z, _p.Z);
                _hi.X = FlintStd::max(_hi.X, _p.X);
                _hi.Y = FlintStd::max(_hi.Y, _p.Y);
                _hi.Z = FlintStd::max(_hi.Z, _p.Z);
            }

            const auto _center = (_lo + _hi) * 0.5f;
            float _radius = 0.f;
            for (ui4 i = first; i < end; ++i)
            {
                const auto& _cluster = source.clusters[order[i]];
                const auto _delta = _cluster.center - _center;
                _radius = FlintStd::max(_radius, FlintStd::hypot(_delta.X, _delta.Y, _delta.Z) + _cluster.radius);
            }

            const auto _index = static_cast<ui4>(nodes.size());
            nodes.push_back({ _center, _radius, first, end });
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
            FlintStd::nth_element(
                order.begin() + first, order.begin() + _mid, order.begin() + end, [&](ui4 a, ui4 b)
                { return source.clusters[a].center.*_axis < source.clusters[b].center.*_axis; });
            nodes[_index].left = BuildNode(first, _mid);
            nodes[_index].right = BuildNode(_mid, end);
            return _index;
        }

        void Release(Slot& slot)
        {
            if (slot.mesh != MeshHandle::Invalid)
            {
                context.DestroyMesh(slot.mesh);
                slot.mesh = MeshHandle::Invalid;
            }
            if (slot.texture != TextureHandle::None)
            {
                context.DestroyTexture(slot.texture);
                slot.texture = TextureHandle::None;
            }

            if (slot.residentIndex != missing)
            {
                residents[slot.residentIndex] = residents.back();
                slots[residents.back()].residentIndex = slot.residentIndex;
                residents.pop_back();
                slot.residentIndex = missing;
            }

            stats.residentBytes -= slot.bytes;
            slot.bytes = 0;
            slot.level = missing;
        }

        ~State()
        {
            // NOTE: Finish outstanding reads before their source callbacks are destroyed.
            jobs.clear();
            while (!residents.empty())
            {
                Release(slots[residents.back()]);
            }
        }

        void Cull(const Perspective& lens, const Matrix4x4& view, const DisplayInfo& display)
        {
            for (const auto& item : visible)
            {
                slots[item.id * 2].wanted = missing;
                slots[item.id * 2 + 1].wanted = missing;
            }
            visible.clear();
            stats.tested = 0;
            const float _tanY = FlintStd::tan(lens.verticalFov * 0.5f);
            const float _tanX = _tanY * display.outputWidth / display.outputHeight;
            const float _planeX = FlintStd::sqrt(1.f + _tanX * _tanX);
            const float _planeY = FlintStd::sqrt(1.f + _tanY * _tanY);
            const float _focal = display.sceneHeight / (2.f * _tanY);

            // NOTE: The editor can apply non-uniform terrain scale before the camera transform.
            const auto _axisLength = [&](::size offset)
            {
                return FlintStd::hypot(view.values[offset], view.values[offset + 1], view.values[offset + 2]);
            };
            const float _scale = FlintStd::max({ _axisLength(0), _axisLength(4), _axisLength(8) });
            const auto _outside = [&](const Vector3& p, float radius)
            {
                radius *= _scale;
                return p.Z + radius < lens.nearPlane || p.Z - radius > lens.farPlane ||
                       FlintStd::abs(p.X) > p.Z * _tanX + radius * _planeX || FlintStd::abs(p.Y) > p.Z * _tanY + radius * _planeY;
            };

            const auto _visit = [&](auto&& visit, ui4 index) -> void
            {
                const auto& _node = nodes[index];
                if (_outside(view.TransformPoint(_node.center), _node.radius))
                {
                    return;
                }

                if (_node.left != missing)
                {
                    visit(visit, _node.left);
                    visit(visit, _node.right);
                    return;
                }

                for (ui4 i = _node.first; i < _node.end; ++i)
                {
                    const auto _id = order[i];
                    const auto& _cluster = source.clusters[_id];
                    const auto _p = view.TransformPoint(_cluster.center);
                    const float _radius = _cluster.radius;
                    ++stats.tested;
                    if (_outside(_p, _radius))
                    {
                        continue;
                    }

                    const float _density = _focal * _scale / FlintStd::max(lens.nearPlane, _p.Z - _radius * _scale);
                    visible.push_back({ _id, _density, 2.f * _radius * _density, _p });
                }
            };

            if (!nodes.empty())
            {
                _visit(_visit, 0);
            }

#ifdef _DEBUG
            const auto _reference =
                FlintStd::count_if(source.clusters.begin(), source.clusters.end(), [&](const StreamCluster& cluster)
                              { return !_outside(view.TransformPoint(cluster.center), cluster.radius); });
            if (static_cast<::size>(_reference) != visible.size())
            {
                throw FlintStd::logic_error("Hierarchy rejected a visible cluster");
            }
#endif

            FlintStd::sort(visible.begin(), visible.end(), [](const Visible& a, const Visible& b)
                      { return a.diameter != b.diameter ? a.diameter > b.diameter : a.id < b.id; });

            stats.visible = static_cast<ui4>(visible.size());
            stats.culled = static_cast<ui4>(source.clusters.size() - visible.size());
        }

        void Plan(const StreamingSettings& settings)
        {
            requests.clear();

            // NOTE: Reserve coverage before refinement so near tiles cannot starve distant ones.
            ui8 _remaining = settings.residentBytes;
            for (ui4 level = 0;; ++level)
            {
                bool _advanced = false;
                for (const auto& item : visible)
                {
                    const auto& _cluster = source.clusters[item.id];
                    const auto _advance = [&](ui4 slotIndex, const auto& levels, auto needsDetail)
                    {
                        auto& _slot = slots[slotIndex];
                        _slot.lastUse = frame;
                        if (level >= levels.size() || level == _slot.failed || (level && _slot.wanted != level - 1))
                        {
                            return;
                        }

                        const auto _bytes = ResidentBytes(levels[level]);
                        const auto _delta = _bytes - (level ? ResidentBytes(levels[level - 1]) : 0);
                        if (_delta > _remaining || Bytes(levels[level]) > settings.uploadBytes)
                        {
                            return;
                        }

                        // NOTE: Use a lower threshold when retaining a finer resident page.
                        const float _bias = _slot.level != missing && _slot.level >= level ? 0.85f : 1.f;
                        if (level && !needsDetail(levels[level - 1], _bias))
                        {
                            return;
                        }

                        _slot.wanted = level;
                        _remaining -= _delta;
                        _advanced = true;
                    };

                    _advance(2 * item.id, _cluster.geometry, [&](const GeometryLevel& lod, float bias)
                             { return item.density * lod.error > settings.errorPixels * bias; });
                    _advance(2 * item.id + 1, _cluster.texture,
                             [&](const TextureLevel& mip, float bias)
                             {
                                 return item.diameter * settings.texelsPerPixel >
                                        FlintStd::max(mip.width, mip.height) * bias;
                             });
                }

                if (!_advanced)
                {
                    break;
                }
            }

            for (const auto& item : visible)
            {
                const auto& _cluster = source.clusters[item.id];
                const auto _enqueue = [&](ui4 slotIndex, const auto& levels)
                {
                    const auto& _slot = slots[slotIndex];
                    if (_slot.wanted != missing && _slot.wanted != _slot.level)
                    {
                        const auto& _level = levels[_slot.wanted];
                        requests.push_back({ slotIndex, _slot.wanted, ResidentBytes(_level), Bytes(_level) });
                    }
                };

                _enqueue(2 * item.id, _cluster.geometry);
                _enqueue(2 * item.id + 1, _cluster.texture);
            }
        }

        void UpdateCache(const StreamingSettings& settings)
        {
            lru.clear();
            if (!requests.empty() || stats.residentBytes > settings.residentBytes)
            {
                for (auto i : residents)
                {
                    const auto& _slot = slots[i];
                    if (_slot.bytes && _slot.level != _slot.wanted)
                    {
                        lru.push_back(i);
                    }
                }

                FlintStd::sort(lru.begin(), lru.end(),
                          [&](ui4 a, ui4 b) { return slots[a].lastUse > slots[b].lastUse; });
            }

            const auto _makeRoom = [&](ui8 bytes)
            {
                while (stats.residentBytes > settings.residentBytes - bytes)
                {
                    if (lru.empty())
                    {
                        throw FlintStd::logic_error("Inconsistent streaming plan");
                    }

                    auto& _slot = slots[lru.back()];
                    lru.pop_back();
                    if (_slot.bytes && _slot.level != _slot.wanted)
                    {
                        Release(_slot);
                        ++stats.evicted;
                    }
                }
            };

            _makeRoom(0);
            for (auto it = jobs.begin(); it != jobs.end();)
            {
                const auto& _request = it->request;
                auto& _slot = slots[_request.slot];
                const bool _wanted = _slot.wanted == _request.level;
                if (it->result.wait_for(FlintStd::chrono::seconds(0)) != FlintStd::future_status::ready ||
                    (_wanted && _request.uploadBytes > settings.uploadBytes - stats.uploadBytes))
                {
                    ++it;
                    continue;
                }

                _slot.busy = false;
                if (_wanted)
                {
                    Page _page;
                    try
                    {
                        _page = it->result.get();
                    }
                    catch (const FlintStd::exception&)
                    {
                        _slot.failed = _request.level;
                        ++stats.failed;
                        it = jobs.erase(it);
                        continue;
                    }

                    Release(_slot);
                    _makeRoom(_request.bytes);
                    if (const auto* _mesh = FlintStd::get_if<GeometryPage>(&_page))
                    {
                        _slot.mesh = context.CreateMesh(_mesh->vertices, _mesh->indices);
                    }
                    else
                    {
                        const auto& _level = source.clusters[_request.slot / 2].texture[_request.level];
                        _slot.texture = context.CreateTexture(_level.width, _level.height,
                                                                  FlintStd::get<FlintEngine::List<Color32>>(_page));
                    }

                    _slot.residentIndex = static_cast<ui4>(residents.size());
                    residents.push_back(_request.slot);
                    _slot.bytes = _request.bytes;
                    _slot.level = _request.level;
                    stats.uploadBytes += _request.uploadBytes;
                    stats.residentBytes += _slot.bytes;
                }

                it = jobs.erase(it);
            }

            for (const auto& request : requests)
            {
                if (jobs.size() >= settings.maxJobs)
                {
                    break;
                }

                auto& _slot = slots[request.slot];
                if (_slot.busy || _slot.level == request.level || _slot.failed == request.level)
                {
                    continue;
                }

                jobs.push_back(
                    { request, FlintStd::async(FlintStd::launch::async, [this, request] { return Read(request); }) });
                _slot.busy = true;
            }

            stats.pending = static_cast<ui4>(jobs.size());
            for (const auto& request : requests)
            {
                const auto& _slot = slots[request.slot];
                if (!_slot.busy && _slot.level != request.level && _slot.failed != request.level)
                {
                    ++stats.pending;
                }
            }
        }

        Page Read(Request request) const
        {
            const auto _id = request.slot / 2;
            const auto _level = request.level;
            const auto& _cluster = source.clusters[_id];
            if (request.slot % 2)
            {
                auto _pixels = source.loadTexture(_id, _level);
                if (_pixels.size() * sizeof(Color32) != request.uploadBytes)
                {
                    throw FlintStd::runtime_error("Unexpected mip size");
                }

                return _pixels;
            }

            auto _mesh = source.loadGeometry(_id, _level);
            const auto& _info = _cluster.geometry[_level];
            if (_mesh.vertices.size() != _info.vertexCount || _mesh.indices.size() != _info.indexCount ||
                *FlintStd::max_element(_mesh.indices.begin(), _mesh.indices.end()) >= _info.vertexCount)
            {
                throw FlintStd::runtime_error("Invalid geometry page");
            }

            return _mesh;
        }

        void Submit(Renderer3D& draw, const Matrix4x4& view)
        {
            for (const auto& item : visible)
            {
                const auto& _cluster = source.clusters[item.id];
                const auto& _geometry = slots[2 * item.id];
                const auto& _texture = slots[2 * item.id + 1];
                auto _matrix = view;
                _matrix.SetTranslation(item.position.X, item.position.Y, item.position.Z);

                const bool _proxy = _geometry.level == missing;
                if (_proxy)
                {
                    ++stats.proxies;
                }
                else
                {
                    stats.triangles += _cluster.geometry[_geometry.level].indexCount / 3;
                }

                Material _material;
                _material.texture = _texture.texture;
                stats.textured += _texture.texture != TextureHandle::None;
                draw.Mesh(_proxy ? _cluster.proxy : _geometry.mesh, _matrix, _material);
            }
        }
    };

    StreamingScene::StreamingScene(RenderContext& context, StreamSource source)
        : m_state(FlintStd::make_unique<State>(context, FlintStd::move(source)))
    {
    }

    StreamingScene::~StreamingScene() = default;

    StreamingStats StreamingScene::GetStats() const noexcept
    {
        return m_state->stats;
    }

    void StreamingScene::Draw(Renderer3D& draw, const Matrix4x4& view, const StreamingSettings& settings)
    {
        if (!settings.IsValid())
        {
            throw FlintStd::invalid_argument("Invalid streaming settings");
        }

        if (!(draw.camera.verticalFov > 0 && draw.camera.verticalFov < 3.14159265f &&
              draw.camera.nearPlane > 0 && draw.camera.farPlane > draw.camera.nearPlane &&
              FlintStd::isfinite(draw.camera.farPlane)))
        {
            throw FlintStd::invalid_argument("Invalid streaming camera");
        }

        auto& _state = *m_state;
        const auto _display = _state.context.GetDisplayInfo();
        if (!_display.sceneHeight || !_display.outputHeight)
        {
            return;
        }

        ++_state.frame;
        _state.stats.uploadBytes = 0;
        _state.stats.triangles = 0;
        _state.stats.proxies = 0;
        _state.stats.textured = 0;
        _state.Cull(draw.camera, view, _display);
        _state.Plan(settings);
        _state.UpdateCache(settings);
        if (_state.stats.residentBytes > settings.residentBytes ||
            _state.stats.uploadBytes > settings.uploadBytes)
        {
            throw FlintStd::logic_error("Streaming budget exceeded");
        }

        _state.Submit(draw, view);
    }
}
