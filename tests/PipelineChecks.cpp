#include "Domain/Type.h"
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Text.h"

// NOTE: PipelineChecks links the CPU graph implementation and supplies its own RenderContext.
#include "Infrastructure/GL/Camera3D.h"
#include "Infrastructure/GL/Primitives.h"
#include "Infrastructure/GL/RenderPipeline.h"
#include <cassert>
#include <numbers>

namespace FlintEngine
{
    struct RenderContext::State
    {
    };

    RenderContext::RenderContext(HWND__*)
    {
    }

    RenderContext::~RenderContext() = default;

    bool RenderContext::Render(Color01, Span<const Renderer2D>, CompositeEffect, Span<const Renderer2D>,
                               const Renderer3D* scene, const TraceScene*, Span<const PostPass> passes,
                               RenderGraph::DynamicGraph*, const MaskBatch*)
    {
        if (passes.empty())
        {
            assert(scene->studioIntensity == 0.f);
            return true;
        }
        assert(scene->studioIntensity == 2.f);
        assert(passes.size() == 2);
        assert(passes[0].parameters[0] == 3.f && passes[1].parameters[0] == 1.f);
        return true;
    }
}

using namespace FlintEngine;

static void CheckMesh(const MeshData& mesh, ui4 triangles)
{
    assert(mesh.indices.size() == triangles * 3);
    for (::size i = 0; i < mesh.indices.size(); i += 3)
    {
        const auto& _a = mesh.vertices.at(mesh.indices[i]);
        const auto _u = mesh.vertices.at(mesh.indices[i + 1]).position - _a.position;
        const auto _v = mesh.vertices.at(mesh.indices[i + 2]).position - _a.position;
        const auto _n = triangles == 4 ? _a.position : _a.normal;
        const float _dot = (_u.Y * _v.Z - _u.Z * _v.Y) * _n.X + (_u.Z * _v.X - _u.X * _v.Z) * _n.Y +
                           (_u.X * _v.Y - _u.Y * _v.X) * _n.Z;
        assert(_dot > 0.f);
    }
}

static void CheckGraph()
{
    using namespace RenderGraph;
    constexpr auto HALF_SIZE = TargetSize{ .divisor = 2 }.Resolve(801, 601);
    static_assert(HALF_SIZE.width == 401 && HALF_SIZE.height == 301);
    static_assert(TargetSize{ 256, 128 }.Resolve(800, 600).height == 128);
    static_assert(!TargetSize{ 0, 128 }.IsValid() && !TargetSize{ 0, 0, 0 }.IsValid());

    DynamicGraph _graph;
    const auto _a = _graph.CreateTarget({ 256, 128 }, TargetFormat::R8Unorm);
    const auto _b = _graph.CreateTarget({ .divisor = 2 });
    const auto _c = _graph.CreateTarget();
    const auto _unused = _graph.CreateTarget();
    const PostPass _pass{ static_cast<PostShader>(1) };
    const auto _reject = [](auto operation)
    {
        try
        {
            operation();
        }
        catch (const FlintStd::invalid_argument&)
        {
            return true;
        }
        return false;
    };

    _graph.AddPass(Target::Result, _pass, { _b, _c });
    _graph.AddPass(_c, _pass, { _a });
    _graph.AddPass(_b, _pass, { _a });
    _graph.AddPass(_unused, _pass);
    assert(_reject([&] { _graph.Compile(true); }));
    assert(_reject([&] { _graph.AddPass(_b, _pass); }));
    assert(_reject([&] { _graph.AddPass(_a, _pass, { _a }); }));
    _graph.AddPass(_a, _pass, { _b });
    assert(_reject([&] { _graph.Compile(true); }));
    _graph.RemovePass(_a);
    _graph.AddPass(_a, { _pass.shader, {}, PostInput::RequireGBuffer });
    assert(_graph.Compile(false).empty());
    const auto _steps = _graph.Compile(true);
    assert(_steps.size() == 4 && _steps[0].size.width == 256);
    assert(_steps[0].format == TargetFormat::R8Unorm);
    _graph.SetParameters(_a, 0.5f);
    assert(_steps[0].pass.parameters[0] == 0.5f);
    assert(_steps[1].sources[0] == 1 && _steps[2].sources[0] == 1);
    assert(_steps[3].sources[0] == 2 && _steps[3].sources[1] == 3);
    _graph.SetEnabled(false);
    assert(_graph.Compile(true).empty());
    _graph.SetEnabled(true);
    assert(_graph.Compile(true).size() == 4);
    _graph.Clear();
    assert(_graph.Compile(true).empty());
    assert(_reject([&] { _graph.AddPass(_a, _pass); }));

    const auto _record = [&](bool branch)
    {
        _graph.Record([&](DynamicGraph& graph)
        {
            Target _chain[4];
            for (::size i = 0; i < 4; ++i)
            {
                _chain[i] = graph.CreateTexture({ { .divisor = 2 } });
                graph.AddComputePass("Filter", _pass.shader, [&](auto& pass)
                {
                    pass.UseTexture(i ? _chain[i - 1] : Target::Scene);
                    pass.WriteTexture(_chain[i]);
                });
            }
            graph.AddRasterPass("Composite", _pass.shader, [&](auto& pass)
            {
                pass.UseTexture(_chain[3]);
                if (branch)
                {
                    pass.UseTexture(_chain[0], 1);
                }
                pass.SetRenderAttachment(Target::Result);
            });
        });
    };
    _record(false);
    const auto _linear = _graph.Compile(false);
    assert(_linear.size() == 5 && _linear[0].lastUse == 1);
    assert(_linear[2].owner == 0 && _linear[3].owner == 1);
    assert(_linear[4].kind == PassKind::Raster && _linear[4].owner == 4);
#ifdef _DEBUG
    assert(_linear[4].name == "Composite");
    const auto _report = _graph.Describe(false, 801, 601);
    assert(_report.find("401 x 301") != UTF8String::NPOS);
    assert(_report.find("4 intermediate textures / 2 Vulkan images") != UTF8String::NPOS);
#endif

    _record(true);
    const auto _branch = _graph.Compile(false);
    assert(_branch[0].lastUse == 4 && _branch[2].owner == 2 && _branch[3].owner == 1);
    assert(_reject([&] { _graph.Record([](DynamicGraph&) {}); }));
    assert(_graph.Compile(true).size() == 5);

    assert(_reject([&]
    {
        _graph.AddRasterPass("Duplicate input", _pass.shader, [](auto& pass)
        {
            pass.UseTexture(Target::Scene);
            pass.UseTexture(Target::Scene);
        });
    }));
    assert(_reject([&]
    {
        _graph.AddComputePass("Missing output", _pass.shader, [](auto&) {});
    }));
}

static void CheckRendererLists()
{
    Renderer3D _draw;
    RendererLists _lists;
    const auto _mesh = static_cast<MeshHandle>(1);
    const auto _instances = static_cast<InstanceHandle>(1);
    const Material _glass{ .blend = BlendMode::Alpha };
    const auto _far = Matrix4x4::Translation(0, 0, 5);

    _draw.filter = { 1, 4, 2 };
    _draw.Mesh(_mesh, {}, {}, { 8 });
    _draw.Instances(_mesh, _instances, {}, {}, { 2 });
    _draw.Instances(_mesh, _instances, {}, {}, { 3 });
    _draw.Mesh(_mesh, {}, {}, { 3, false });
    _draw.Mesh(_mesh, {}, _glass, { 4 });
    _draw.Mesh(_mesh, _far, _glass, { 6 });
    _draw.Mesh(_mesh, _far, _glass, { 4 });

    _draw.BuildLists(_lists, true);
    assert(_lists.sources.size() == 6 && _lists.sources[0] == 1);
    assert(_lists.opaque.size() == 2 && _lists.shadow.size() == 2);
    assert(_lists.shadow[0].batch == 0 && _lists.opaque[0].batch == 1);
    assert(_lists.opaque[0].index == _lists.shadow[1].index);
    assert(_lists.transparent.size() == 3 && _lists.transparent[0].index == 4);
    assert(_lists.transparent[1].index == 5 && _lists.transparent[2].index == 3);

    _draw.BuildLists(_lists, false);
    assert(_lists.shadow.empty() && _lists.opaque[0].batch == 0);
    _draw.filter = { 0, 0, 0 };
    _draw.BuildLists(_lists, true);
    assert(_lists.sources.empty() && _lists.transparent.empty());

    _draw.Clear();
    _draw.filter = { 1, 1, 2 };
    const Vertex3D _vertices[]{ { { 0, 0, 0 }, { 1, 1, 1, 1 } } };
    const ui4 _indices[]{ 0, 0, 0 };
    _draw.Mesh(_vertices, _indices, {}, {}, { 2 });
    _draw.Mesh(_vertices, _indices, {}, _glass);
    _draw.Mesh(_vertices, _indices, {});
    _draw.BuildLists(_lists, true);
    assert(_lists.shadow[0].dynamic == 0 && _lists.transparent[0].dynamic == 1);
    assert(_lists.opaque[0].dynamic == 2);
}

static void CheckMatrices()
{
    constexpr auto UI_PASS = Matrix3x3::Translation(7, 9) * Matrix3x3::Scale(2, -3);
    static_assert(UI_PASS.TransformPoint({ 2, 4 }).x == 11 && UI_PASS.TransformPoint({ 2, 4 }).y == -3);
    static_assert(UI_PASS.TransformDirection({ 2, 4 }).y == -12);
    constexpr auto MODEL = Matrix4x4::Translation(1, 2, 3) * Matrix4x4::Scale(2, 3, 4);
    static_assert(MODEL.IsAffine() && MODEL.values[5] == 3 && MODEL.values[14] == 3);

    const auto _near = [](float a, float b) { return FlintStd::abs(a - b) < 0.00001f; };
    constexpr float QUARTER = FlintStd::numbers::pi_v<float> / 2;
    const auto _rotated = Matrix3x3::Rotation(QUARTER).TransformPoint({ 1, 0 });
    assert(_near(_rotated.x, 0) && _near(_rotated.y, 1));
    assert(_near(Matrix4x4::RotationX(QUARTER).TransformPoint({ 0, 1, 0 }).Z, 1));
    assert(_near(Matrix4x4::RotationY(QUARTER).TransformPoint({ 0, 0, 1 }).X, 1));
    assert(_near(Matrix4x4::RotationZ(QUARTER).TransformPoint({ 1, 0, 0 }).Y, 1));
    assert(MODEL.TransformDirection({ 1, 1, 1 }).Z == 4);
    assert(MODEL.TransformPoint({ 1, 1, 1 }).Z == 7);

    for (int i = 0; i < 256; ++i)
    {
        const float _t = float(i) * 0.07f;
        const Camera3D _camera{ _t, 3, -5, -_t, _t * 0.03f };
        const auto _view = _camera.View();
        const auto _origin = _view.TransformPoint({ _t, 3, -5 });
        assert(_near(_origin.X, 0) && _near(_origin.Y, 0) && _near(_origin.Z, 0));
        const auto _matrix = Matrix4x4::RotationY(_t) * MODEL;
        const auto _reference = _view * _matrix;
        const auto _actual = _view.MultiplyAffine(_matrix);
        assert(_actual.IsAffine());
        for (int j = 0; j < 16; ++j)
        {
            assert(_near(_reference.values[j], _actual.values[j]));
        }
    }

    Matrix4x4 _left;
    Matrix4x4 _right;
    for (int i = 0; i < 16; ++i)
    {
        _left.values[i] = float(i - 4);
        _right.values[i] = float(i % 5 - i);
    }
    const auto _dense = _left * _right;
    for (int col = 0; col < 4; ++col)
    {
        for (int row = 0; row < 4; ++row)
        {
            float _sum = 0.f;
            for (int k = 0; k < 4; ++k)
            {
                _sum += _left.values[4 * k + row] * _right.values[4 * col + k];
            }
            assert(_dense.values[4 * col + row] == _sum);
        }
    }

    Matrix4x4 _projective;
    _projective.values[3] = 0.5f;
    assert(!_projective.IsAffine());
    const Camera3D _camera{ 2, 0, 0 };
    assert(_camera.Apply(_projective).values[0] == 0.f);

    Renderer2D _draw;
    Matrix3x3 _invalid;
    _invalid.values[2] = 1.f;
    try
    {
        _draw.SetTransform(_invalid);
        assert(false);
    }
    catch (const FlintStd::invalid_argument&)
    {
    }
}

int main()
{
    CheckMatrices();
    CheckRendererLists();
    CheckGraph();
    CheckMesh(MakeTorus(), 96 * 40 * 2);
    CheckMesh(MakeCylinder(), 64 * 4);
    CheckMesh(MakeTetrahedron(), 4);

    RenderContext _context(nullptr);
    RenderPipeline _pipeline({});
    using Event = RenderPipeline::Event;
    int _sequence = 0;
    _pipeline.AddPass(Event::AfterScene, [&](Renderer3D&) { _sequence = _sequence * 10 + 4; });
    _pipeline.SetOpaquePass([&](Renderer3D&) { _sequence = _sequence * 10 + 3; });
    _pipeline.AddPass(Event::BeforeScene, [&](Renderer3D&) { _sequence = 1; });
    _pipeline.AddPass(Event::BeforeScene, [&](Renderer3D&) { _sequence = _sequence * 10 + 2; });
    const auto _light = _pipeline.AddPass(Event::BeforeScene, [](Renderer3D& draw) { draw.studioIntensity = 2.f; });
    const auto _shader = static_cast<PostShader>(1);
    const auto _last = _pipeline.AddPostPass({ _shader, { 1.f } }, 20);
    const auto _first = _pipeline.AddPostPass({ _shader, {} }, 10);
    assert(_pipeline.SetPostParameters(_first, 3.f));
    assert(_pipeline.Render(_context, { 0, 0, 0, 1 }));
    assert(_sequence == 1234);
    assert(_pipeline.RemovePass(_last));
    assert(!_pipeline.RemovePass(_last));
    assert(_pipeline.SetEnabled(_first, false));
    assert(_pipeline.SetEnabled(_light, false));
    assert(_pipeline.Render(_context, { 0, 0, 0, 1 }));
}
