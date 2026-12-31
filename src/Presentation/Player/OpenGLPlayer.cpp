#include "Domain/Std/Errors.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"

#include "Player.h"
#include "PlayerScene.h"
#include "PlayerShaders.h"
#include <GL/gl.h>

namespace FlintEngine
{
    using namespace Presentation;

    namespace
    {
        template<class Function>
        Function* Load(const char* name)
        {
            const auto _proc = wglGetProcAddress(name);
            if (!_proc || reinterpret_cast<uintptr_t>(_proc) <= 3 || reinterpret_cast<intptr_t>(_proc) == -1)
            {
                throw FlintStd::runtime_error((UTF8String("OpenGL 4.5 required: ") + name).c_str());
            }
            return reinterpret_cast<Function*>(_proc);
        }

        struct Surface
        {
            HWND window;
            HDC dc;
            HGLRC context = nullptr;

            explicit Surface(HWND handle)
                : window(handle)
                , dc(GetDC(handle))
            {
            }

            void Open()
            {
                PIXELFORMATDESCRIPTOR _format{};
                _format.nSize = sizeof(_format);
                _format.nVersion = 1;
                _format.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
                _format.iPixelType = PFD_TYPE_RGBA;
                _format.cColorBits = 32;
                _format.cDepthBits = 24;
                const auto _index = ChoosePixelFormat(dc, &_format);
                if (!_index || !SetPixelFormat(dc, _index, &_format))
                {
                    throw FlintStd::runtime_error("No OpenGL window pixel format");
                }
                context = wglCreateContext(dc);
                if (!context || !wglMakeCurrent(dc, context))
                {
                    throw FlintStd::runtime_error("Cannot initialize OpenGL");
                }
                const auto _create = Load<HGLRC(HDC, HGLRC, const int*)>("wglCreateContextAttribsARB");
                // WGL_CONTEXT_MAJOR_VERSION_ARB, MINOR_VERSION and CORE_PROFILE_BIT.
                const int _attributes[]{ 0x2091, 4, 0x2092, 5, 0x9126, 1, 0 };
                const auto _core = _create(dc, nullptr, _attributes);
                if (!_core)
                {
                    throw FlintStd::runtime_error("OpenGL 4.5 core profile unavailable");
                }
                wglMakeCurrent(nullptr, nullptr);
                wglDeleteContext(context);
                context = _core;
                if (!wglMakeCurrent(dc, context))
                {
                    throw FlintStd::runtime_error("Cannot activate OpenGL 4.5");
                }
            }

            ~Surface()
            {
                if (context)
                {
                    wglMakeCurrent(nullptr, nullptr);
                    wglDeleteContext(context);
                }
                ReleaseDC(window, dc);
            }
        };

        GLuint Compile(GLenum stage, const char* source)
        {
            const auto _shader = Load<GLuint(GLenum)>("glCreateShader")(stage);
            Load<void(GLuint, GLsizei, const char* const*, const GLint*)>("glShaderSource")(_shader, 1, &source, nullptr);
            Load<void(GLuint)>("glCompileShader")(_shader);
            GLint _ok{};
            Load<void(GLuint, GLenum, GLint*)>("glGetShaderiv")(_shader, 0x8B81, &_ok);
            if (!_ok)
            {
                char _log[2048]{};
                Load<void(GLuint, GLsizei, GLsizei*, char*)>("glGetShaderInfoLog")(_shader, sizeof(_log), nullptr, _log);
                throw FlintStd::runtime_error(_log);
            }
            return _shader;
        }

        GLuint Link(const char* vertex, const char* fragment)
        {
            const auto _program = Load<GLuint()>("glCreateProgram")();
            const auto _attach = Load<void(GLuint, GLuint)>("glAttachShader");
            _attach(_program, Compile(0x8B31, vertex));
            _attach(_program, Compile(0x8B30, fragment));
            Load<void(GLuint)>("glLinkProgram")(_program);
            GLint _ok{};
            Load<void(GLuint, GLenum, GLint*)>("glGetProgramiv")(_program, 0x8B82, &_ok);
            if (!_ok)
            {
                char _log[2048]{};
                Load<void(GLuint, GLsizei, GLsizei*, char*)>("glGetProgramInfoLog")(_program, sizeof(_log), nullptr, _log);
                throw FlintStd::runtime_error(_log);
            }
            return _program;
        }

        class OpenGLPlayer
        {
            Surface m_surface;
            GLuint m_flat = 0, m_mesh = 0;
            void (*m_use)(GLuint){};
            void (*m_data)(GLenum, ptrdiff_t, const void*, GLenum){};
            void (*m_attribute)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*){};
            static constexpr GLenum ARRAY_BUFFER = 0x8892;
            static constexpr GLenum UNIFORM_BUFFER = 0x8A11;
            static constexpr GLenum STREAM_DRAW = 0x88E0;

            void Draw(GLuint program, const PlayerBatch& batch)
            {
                if (batch.vertices.empty())
                {
                    return;
                }
                m_use(program);
                m_data(UNIFORM_BUFFER, sizeof(batch.parameters), batch.parameters.data(), STREAM_DRAW);
                m_data(ARRAY_BUFFER, batch.vertices.size() * sizeof(BatchVertex), batch.vertices.data(), STREAM_DRAW);
                m_attribute(0, program == m_flat ? 2 : 3, GL_FLOAT, GL_FALSE, sizeof(BatchVertex), nullptr);
                glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(batch.vertices.size()));
            }

        public:
            explicit OpenGLPlayer(HWND handle)
                : m_surface(handle)
            {
                m_surface.Open();
                m_flat = Link(FlatVertex, FlatFragment);
                m_mesh = Link(MeshVertex, MeshFragment);
                m_use = Load<void(GLuint)>("glUseProgram");
                m_data = Load<void(GLenum, ptrdiff_t, const void*, GLenum)>("glBufferData");
                m_attribute = Load<void(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*)>("glVertexAttribPointer");
                GLuint _vao{}, _buffers[2]{};
                Load<void(GLsizei, GLuint*)>("glGenVertexArrays")(1, &_vao);
                Load<void(GLuint)>("glBindVertexArray")(_vao);
                Load<void(GLsizei, GLuint*)>("glGenBuffers")(2, _buffers);
                Load<void(GLenum, GLuint)>("glBindBuffer")(ARRAY_BUFFER, _buffers[0]);
                Load<void(GLenum, GLuint, GLuint)>("glBindBufferBase")(UNIFORM_BUFFER, 0, _buffers[1]);
                const auto _enable = Load<void(GLuint)>("glEnableVertexAttribArray");
                _enable(0);
                _enable(1);
                m_attribute(1, 4, GL_FLOAT, GL_FALSE, sizeof(BatchVertex),
                            reinterpret_cast<const void*>(offsetof(BatchVertex, color)));
            }

            void Present(const PlayerFrame& frame, si4 width, si4 height)
            {
                glViewport(0, 0, width, height);
                glClearColor(0.06f, 0.08f, frame.blue, 1);
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                glDisable(GL_DEPTH_TEST);
                Draw(m_flat, frame.flat);
                glEnable(GL_DEPTH_TEST);
                Draw(m_mesh, frame.mesh);
                if (glGetError() != GL_NO_ERROR || !SwapBuffers(m_surface.dc))
                {
                    throw FlintStd::runtime_error("OpenGL frame failed");
                }
            }
        };
    }

    PlayerRenderer CreatePlayerRenderer(HWND handle)
    {
        return [_player = FlintStd::make_shared<OpenGLPlayer>(handle)](const PlayerFrame& frame, si4 width, si4 height)
        {
            _player->Present(frame, width, height);
        };
    }
}
