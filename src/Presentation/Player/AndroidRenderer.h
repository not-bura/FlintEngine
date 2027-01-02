#pragma once
#include "Domain/Std/Containers.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Math.h"

#include "SceneGeometry.h"
#include "Presentation/Scene/SceneView.h"
#include "Infrastructure/GL/Camera3D.h"
#include "Infrastructure/GL/Primitives.h"
#include "Presentation/Scene/Scene2D.h"
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/native_window.h>
#include <numbers>

namespace FlintEngine::Presentation
{
    class AndroidRenderer
    {
        EGLDisplay m_display = EGL_NO_DISPLAY;
        EGLContext m_context = EGL_NO_CONTEXT;
        EGLSurface m_surface = EGL_NO_SURFACE;
        GLuint m_program = 0, m_flat = 0;
        GLint m_model = 0, m_projection = 0, m_tint = 0, m_flatModel = 0, m_scale = 0;
        struct Mesh
        {
            GLuint buffer = 0;
            GLsizei count = 0;
        };
        Mesh m_cube, m_floor, m_rect, m_triangle, m_circle, m_terrain;
        GLuint m_grid = 0;
        GLsizei m_instances = 0;
        FlintEngine::Array<Mesh, 3> m_solids = decltype(m_solids)::Filled(Mesh{ 0, 0 });
        FlintEngine::Array<Vector3, 6> m_faces = decltype(m_faces)::Filled(Vector3(0.f, 0.f, 0.f));
        sf4 m_gray = 0.55f;

        static GLuint Shader(GLenum type, const char* source)
        {
            const auto _shader = glCreateShader(type);
            glShaderSource(_shader, 1, &source, nullptr);
            glCompileShader(_shader);
            GLint _ok{};
            glGetShaderiv(_shader, GL_COMPILE_STATUS, &_ok);
            if (!_ok)
            {
                char _log[1024]{};
                glGetShaderInfoLog(_shader, sizeof(_log), nullptr, _log);
                throw FlintStd::runtime_error(_log);
            }
            return _shader;
        }

        static GLuint Link(const char* vertex, const char* fragment)
        {
            const auto _program = glCreateProgram();
            const auto _vertex = Shader(GL_VERTEX_SHADER, vertex);
            const auto _fragment = Shader(GL_FRAGMENT_SHADER, fragment);
            glAttachShader(_program, _vertex);
            glAttachShader(_program, _fragment);
            glLinkProgram(_program);
            glDeleteShader(_vertex);
            glDeleteShader(_fragment);
            GLint _ok{};
            glGetProgramiv(_program, GL_LINK_STATUS, &_ok);
            if (!_ok)
            {
                char _log[1024]{};
                glGetProgramInfoLog(_program, sizeof(_log), nullptr, _log);
                throw FlintStd::runtime_error(_log);
            }
            return _program;
        }

        static Mesh Upload(const FlintEngine::List<Vector3>& points)
        {
            Mesh _mesh{};
            glGenBuffers(1, &_mesh.buffer);
            glBindBuffer(GL_ARRAY_BUFFER, _mesh.buffer);
            glBufferData(GL_ARRAY_BUFFER, points.size() * sizeof(Vector3), points.data(), GL_STATIC_DRAW);
            _mesh.count = static_cast<GLsizei>(points.size());
            return _mesh;
        }

        static Mesh UploadSolid(const MeshData& data)
        {
            FlintEngine::List<Vector3> _points;
            _points.reserve(data.indices.size());
            for (auto index : data.indices)
            {
                _points.push_back(data.vertices.at(index).position);
            }
            return Upload(_points);
        }

        void Draw(Mesh mesh, const Matrix4x4& model, Vector3 color, GLint start = 0, GLsizei count = 0)
        {
            glUniformMatrix4fv(m_model, 1, GL_FALSE, model.values);
            glUniform3f(m_tint, color.X, color.Y, color.Z);
            glBindBuffer(GL_ARRAY_BUFFER, mesh.buffer);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vector3), nullptr);
            glDrawArrays(GL_TRIANGLES, start, count ? count : mesh.count);
        }

        void Grid(const Runtime::SceneProgram& program)
        {
            const auto _models = GridModels(program);
            glGenBuffers(1, &m_grid);
            glBindBuffer(GL_ARRAY_BUFFER, m_grid);
            glBufferData(GL_ARRAY_BUFFER, _models.size() * sizeof(Matrix4x4), _models.data(), GL_STATIC_DRAW);
            m_instances = static_cast<GLsizei>(_models.size());
        }

        void Terrain(const Runtime::SceneProgram& program)
        {
            m_terrain = Upload(TerrainPoints(program));
        }

        void Geometry(const Runtime::SceneProgram& program)
        {
            const auto _face = program.BindContext("FaceColor");
            m_gray = program.Value("FloorIntensity", 0.55f);
            FlintEngine::List<Vector3> _cube;
            constexpr ui4 CORNERS[]{ 0, 1, 3, 0, 3, 2, 4, 6, 7, 4, 7, 5,
                                     0, 2, 6, 0, 6, 4, 1, 5, 7, 1, 7, 3,
                                     2, 3, 7, 2, 7, 6, 0, 4, 5, 0, 5, 1 };
            for (auto i : CORNERS)
            {
                _cube.emplace_back(i & 1 ? 1 : -1, i & 2 ? 1 : -1, i & 4 ? 1 : -1);
            }
            m_cube = Upload(_cube);
            for (ui4 i = 0; i < 6; ++i)
            {
                sf4 _rgb[]{ 1, 1, 1 };
                if (_face)
                {
                    _face(i < 2 ? i : i < 4 ? 2 : 3, { {}, _rgb });
                }
                m_faces[i] = _face ? Vector3{ _rgb[0], _rgb[1], _rgb[2] } : Vector3{ 0.28f, 0.65f, 1.f };
            }
            m_floor = Upload({ { -0.5f, 0, -0.5f }, { 0.5f, 0, -0.5f }, { 0.5f, 0, 0.5f },
                               { -0.5f, 0, -0.5f }, { 0.5f, 0, 0.5f }, { -0.5f, 0, 0.5f } });
            m_rect = Upload({ { -1, -1, 0 }, { 1, -1, 0 }, { 1, 1, 0 },
                              { -1, -1, 0 }, { 1, 1, 0 }, { -1, 1, 0 } });
            m_triangle = Upload({ { 0, -1, 0 }, { -1, 1, 0 }, { 1, 1, 0 } });
            FlintEngine::List<Vector3> _circle;
            for (ui4 i = 0; i < 96; ++i)
            {
                _circle.emplace_back(0, 0, 0);
                for (ui4 j = i; j <= i + 1; ++j)
                {
                    const auto _angle = j * FlintStd::numbers::pi_v<float> / 48.f;
                    _circle.emplace_back(FlintStd::cos(_angle), FlintStd::sin(_angle), 0);
                }
            }
            m_circle = Upload(_circle);
        }

    public:
        AndroidRenderer() = default;
        AndroidRenderer(const AndroidRenderer&) = delete;
        AndroidRenderer& operator = (const AndroidRenderer&) = delete;

        ~AndroidRenderer()
        {
            if (m_display != EGL_NO_DISPLAY)
            {
                // NOTE: All GL resources belong to this surface's private context.
                eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
                if (m_context != EGL_NO_CONTEXT)
                {
                    eglDestroyContext(m_display, m_context);
                }
                if (m_surface != EGL_NO_SURFACE)
                {
                    eglDestroySurface(m_display, m_surface);
                }
                eglTerminate(m_display);
            }
        }

        void Open(ANativeWindow* window, const Runtime::SceneProgram& program, const SceneView& scene)
        {
            m_display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
            const EGLint _attributes[]{ EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
                                        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE };
            EGLConfig _config{};
            EGLint _count{}, _format{};
            if (!eglInitialize(m_display, nullptr, nullptr) ||
                !eglChooseConfig(m_display, _attributes, &_config, 1, &_count) || !_count ||
                !eglGetConfigAttrib(m_display, _config, EGL_NATIVE_VISUAL_ID, &_format))
            {
                throw FlintStd::runtime_error("No GLES 3 window configuration");
            }
            ANativeWindow_setBuffersGeometry(window, 0, 0, _format);
            const EGLint _version[]{ EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
            m_surface = eglCreateWindowSurface(m_display, _config, window, nullptr);
            m_context = eglCreateContext(m_display, _config, EGL_NO_CONTEXT, _version);
            if (!m_surface || !m_context || !eglMakeCurrent(m_display, m_surface, m_surface, m_context))
            {
                throw FlintStd::runtime_error("Cannot create GLES 3 context");
            }
            m_flat = Link(
#include "flat.vert.inc"
                ,
#include "flat.frag.inc"
            );
            m_program = Link(
#include "mesh.vert.inc"
                ,
#include "mesh.frag.inc"
            );
            glEnableVertexAttribArray(0);
            m_model = glGetUniformLocation(m_program, "model");
            m_projection = glGetUniformLocation(m_program, "projection");
            m_tint = glGetUniformLocation(m_program, "materialTint");
            m_flatModel = glGetUniformLocation(m_flat, "model");
            m_scale = glGetUniformLocation(m_flat, "scale");
            Geometry(program);
            if (!scene.grids.empty())
            {
                Grid(program);
            }
            if (!scene.terrain.empty())
            {
                Terrain(program);
            }
        }

        template<class Palette>
        bool Render(const SceneView& scene, const Runtime::Scene2D& shapes, sf4 blue, Palette palette)
        {
            EGLint _width{}, _height{};
            if (!eglQuerySurface(m_display, m_surface, EGL_WIDTH, &_width) ||
                !eglQuerySurface(m_display, m_surface, EGL_HEIGHT, &_height) || !_width || !_height)
            {
                return false;
            }
            glViewport(0, 0, _width, _height);
            glClearColor(0.063f, 0.094f, blue, 1);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glDisable(GL_DEPTH_TEST);
            glUseProgram(m_flat);
            glUniform2f(m_scale, 2.f / _width, 2.f / _height);
            shapes.VisitShapes(_width, _height, [&](Runtime::Shape shape, ui4 slot, const Matrix3x3& matrix)
            {
                glUniformMatrix3fv(m_flatModel, 1, GL_FALSE, matrix.values);
                const auto _mesh = shape == Runtime::Shape::Triangle ? m_triangle :
                                   shape == Runtime::Shape::Circle ? m_circle : m_rect;
                const auto _color = palette(shape, slot);
                glVertexAttrib4f(1, _color.X, _color.Y, _color.Z, 1);
                glBindBuffer(GL_ARRAY_BUFFER, _mesh.buffer);
                glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vector3), nullptr);
                glDrawArrays(GL_TRIANGLES, 0, _mesh.count);
            });

            Camera3D _camera;
            for (size i = 0; i < scene.Objects().size(); ++i)
            {
                if (scene.Objects()[i].Has("Camera"))
                {
                    const auto _pose = scene.Pose(i);
                    constexpr auto RAD = FlintStd::numbers::pi_v<float> / 180;
                    _camera = { _pose.position.X, _pose.position.Y, _pose.position.Z,
                                _pose.rotation.Y * RAD, _pose.rotation.X * RAD };
                    break;
                }
            }
            // NOTE: Flint cameras look along positive Z. GLES clips Z between -W and W.
            const auto _f = 1.f / FlintStd::tan(_camera.verticalFov * 0.5f);
            constexpr float NEAR_PLANE = 0.1f, FAR_PLANE = 1000.f;
            const Matrix4x4 _perspective{ { _f * _height / _width, 0, 0, 0, 0, _f, 0, 0,
                                           0, 0, (FAR_PLANE + NEAR_PLANE) / (FAR_PLANE - NEAR_PLANE), 1,
                                           0, 0, -2 * FAR_PLANE * NEAR_PLANE / (FAR_PLANE - NEAR_PLANE), 0 } };
            glEnable(GL_DEPTH_TEST);
            glUseProgram(m_program);
            glUniformMatrix4fv(m_projection, 1, GL_FALSE, _perspective.values);
            const auto _view = _camera.View();
            for (auto i : scene.floors)
            {
                Draw(m_floor, _view * scene.transforms.World(i), { m_gray, m_gray, m_gray });
            }
            for (auto i : scene.meshes)
            {
                const auto _model = _view * scene.transforms.World(i) * Matrix4x4::Scale(0.5f, 0.5f, 0.5f);
                for (si4 face = 0; face < 6; ++face)
                {
                    Draw(m_cube, _model, m_faces[face], face * 6, 6);
                }
            }
            for (size kind = 0; kind < scene.primitives.size(); ++kind)
            {
                for (auto i : scene.primitives[kind])
                {
                    if (!m_solids[kind].buffer)
                    {
                        m_solids[kind] = UploadSolid(kind == 0 ? MakeTorus() : kind == 1 ? MakeTetrahedron() : MakeCylinder());
                    }
                    const Vector3 _colors[]{ { 0.23f, 0.78f, 0.94f }, { 1, 0.52f, 0.22f }, { 0.4f, 0.92f, 0.66f } };
                    Draw(m_solids[kind], _view * scene.transforms.World(i) * Matrix4x4::Scale(0.5f, 0.5f, 0.5f), _colors[kind]);
                }
            }
            for (auto i : scene.terrain)
            {
                Draw(m_terrain, _view * scene.ModelAt(i, 0, 0, { 19.2f, 10.8f, 1 }), { 0.38f, 0.73f, 0.45f });
            }
            if (m_instances)
            {
                const auto _instanced = glGetUniformLocation(m_program, "instanced");
                glUniform1i(_instanced, 1);
                glBindBuffer(GL_ARRAY_BUFFER, m_grid);
                for (GLuint i = 0; i < 4; ++i)
                {
                    glEnableVertexAttribArray(i + 4);
                    glVertexAttribPointer(i + 4, 4, GL_FLOAT, GL_FALSE, sizeof(Matrix4x4),
                                          reinterpret_cast<const void*>(i * 4 * sizeof(sf4)));
                    glVertexAttribDivisor(i + 4, 1);
                }
                glBindBuffer(GL_ARRAY_BUFFER, m_cube.buffer);
                glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vector3), nullptr);
                glUniform3f(m_tint, 0.53f, 0.72f, 0.89f);
                for (auto i : scene.grids)
                {
                    const auto _model = _view * scene.ModelAt(i, 0, 0, { 19.2f, 10.5f, 1 });
                    glUniformMatrix4fv(m_model, 1, GL_FALSE, _model.values);
                    glDrawArraysInstanced(GL_TRIANGLES, 0, m_cube.count, m_instances);
                }
                for (GLuint i = 4; i < 8; ++i)
                {
                    glDisableVertexAttribArray(i);
                }
                glUniform1i(_instanced, 0);
            }
            return eglSwapBuffers(m_display, m_surface);
        }
    };
}
