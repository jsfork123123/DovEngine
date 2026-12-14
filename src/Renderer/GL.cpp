#include <DovEngine/RHI.hpp>
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include "Shaders.hpp"
#include <algorithm>
#include <cstring>
namespace Dov {
namespace {
template <typename T> T load(const char *name) {
    auto f = SDL_GL_GetProcAddress(name);
    if (!f)
        throw std::runtime_error(std::string("OpenGL missing ") + name);
    return reinterpret_cast<T>(f);
}
class GL final : public DovRHI {
    SDL_Window *window = nullptr;
    SDL_GLContext ctx = nullptr;
    GLuint atlas = 0, program = 0, vao = 0, buffer = 0, fbo = 0, color = 0, depth = 0;
    Image image;
    std::string info;
#define GLFN(type, name) type name = nullptr;
#define DOV_FUNCTIONS(X)                                                                                     \
    X(PFNGLCREATESHADERPROC, glCreateShader)                                                                 \
    X(PFNGLSHADERSOURCEPROC, glShaderSource) X(PFNGLCOMPILESHADERPROC, glCompileShader) X(                   \
        PFNGLGETSHADERIVPROC, glGetShaderiv) X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog)                \
        X(PFNGLDELETESHADERPROC, glDeleteShader) X(PFNGLCREATEPROGRAMPROC, glCreateProgram) X(               \
            PFNGLATTACHSHADERPROC, glAttachShader) X(PFNGLLINKPROGRAMPROC,                                   \
                                                     glLinkProgram) X(PFNGLUSEPROGRAMPROC, glUseProgram)     \
            X(PFNGLGETPROGRAMIVPROC, glGetProgramiv) X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays) X(       \
                PFNGLBINDVERTEXARRAYPROC, glBindVertexArray) X(PFNGLBINDBUFFERBASEPROC, glBindBufferBase)    \
                X(PFNGLVERTEXATTRIBIPOINTERPROC, glVertexAttribIPointer) X(PFNGLGENBUFFERSPROC,              \
                                                                           glGenBuffers)                     \
                    X(PFNGLBINDBUFFERPROC, glBindBuffer) X(PFNGLBUFFERDATAPROC, glBufferData)                \
                        X(PFNGLENABLEVERTEXATTRIBARRAYPROC,                                                  \
                          glEnableVertexAttribArray) X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer)  \
                            X(PFNGLUNIFORMMATRIX4FVPROC, glUniformMatrix4fv) X(PFNGLGENFRAMEBUFFERSPROC,     \
                                                                               glGenFramebuffers)            \
                                X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) X(PFNGLGENRENDERBUFFERSPROC,  \
                                                                                 glGenRenderbuffers)         \
                                    X(PFNGLBINDRENDERBUFFERPROC, glBindRenderbuffer)                         \
                                        X(PFNGLRENDERBUFFERSTORAGEPROC, glRenderbufferStorage)               \
                                            X(PFNGLFRAMEBUFFERRENDERBUFFERPROC, glFramebufferRenderbuffer)   \
                                                X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus) \
                                                    X(decltype(&::glViewport),                               \
                                                      glViewport) X(decltype(&::glClearColor), glClearColor) \
                                                        X(decltype(&::glClear),                              \
                                                          glClear) X(decltype(&::glEnable), glEnable) X(decltype(&::glDisable), glDisable) X(decltype(&::glBlendFunc), glBlendFunc)        \
                                                            X(decltype(&::glDrawArrays), glDrawArrays) X(    \
                                                                decltype(&::glReadPixels), glReadPixels)     \
                                                                X(decltype(&::glGetString), glGetString)     \
                                                                    X(decltype(&::glGetError), glGetError)
    DOV_FUNCTIONS(GLFN)
    void shader(GLenum kind, const char *src) {
        auto s = glCreateShader(kind);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        GLint ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char msg[2048]{};
            glGetShaderInfoLog(s, sizeof(msg), nullptr, msg);
            throw std::runtime_error(msg);
        }
        glAttachShader(program, s);
        glDeleteShader(s);
    }

  public:
    ~GL() override {
        // All GL objects belong to this unshared context.
        if (ctx)
            SDL_GL_DestroyContext(ctx);
        if (window)
            SDL_DestroyWindow(window);
    }
    void init() {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 5);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        window = SDL_CreateWindow("DovRHI", 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
        if (!window || !(ctx = SDL_GL_CreateContext(window)))
            throw std::runtime_error(SDL_GetError());
#define BIND(type, name) name = load<type>(#name);
        DOV_FUNCTIONS(BIND)
        info = std::string("OpenGL ") + (const char *)glGetString(GL_VERSION) + " / " +
               (const char *)glGetString(GL_RENDERER);
        log(info);
        program = glCreateProgram();
        shader(GL_VERTEX_SHADER, Shader::vert);
        shader(GL_FRAGMENT_SHADER, Shader::frag);
        glLinkProgram(program);
        GLint ok = 0;
        glGetProgramiv(program, GL_LINK_STATUS, &ok);
        if (!ok)
            throw std::runtime_error("GLSL link failed");
        glUseProgram(program);
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glGenBuffers(1, &buffer);
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        for (int k = 0; k < 2; k++) {
            glEnableVertexAttribArray(k);
            glVertexAttribPointer(k, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                                  reinterpret_cast<void *>(k ? offsetof(Vertex, color) : 0));
        }
        glEnableVertexAttribArray(2);
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              reinterpret_cast<void *>(offsetof(Vertex, uv)));
        glVertexAttribIPointer(3, 3, GL_UNSIGNED_INT, sizeof(Vertex),
                               reinterpret_cast<void *>(offsetof(Vertex, info)));
        glEnableVertexAttribArray(4);
        glEnableVertexAttribArray(5);
        glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              reinterpret_cast<void *>(offsetof(Vertex, normal)));
        glVertexAttribPointer(5, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              reinterpret_cast<void *>(offsetof(Vertex, surface)));
        glGenBuffers(1, &atlas);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, atlas);
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glGenRenderbuffers(1, &color);
        glGenRenderbuffers(1, &depth);
        glEnable(GL_DEPTH_TEST);
    }
    std::string device() const override { return info; }
    const Image &render(const Frame &f, int w, int h) override {
        if (!SDL_GL_MakeCurrent(window, ctx))
            throw std::runtime_error(SDL_GetError());
        if (w != image.width || h != image.height) {
            image.resize(w, h);
            for (GLuint r : {color, depth}) {
                glBindRenderbuffer(GL_RENDERBUFFER, r);
                glRenderbufferStorage(GL_RENDERBUFFER, r == color ? GL_RGBA8 : GL_DEPTH_COMPONENT24, w, h);
                glFramebufferRenderbuffer(GL_FRAMEBUFFER,
                                          r == color ? GL_COLOR_ATTACHMENT0 : GL_DEPTH_ATTACHMENT,
                                          GL_RENDERBUFFER, r);
            }
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
                throw std::runtime_error("GL framebuffer incomplete");
        }
        glViewport(0, 0, w, h);
        glClearColor(f.clear.r, f.clear.g, f.clear.b, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glUniformMatrix4fv(0, 1, GL_FALSE, &f.vp[0][0]);
        glBufferData(GL_ARRAY_BUFFER, f.vertices.size() * sizeof(Vertex), f.vertices.data(), GL_STREAM_DRAW);
        glBufferData(GL_SHADER_STORAGE_BUFFER, f.texels.size() * 4, f.texels.data(), GL_STREAM_DRAW);
        const auto worldVertices = f.vertices.size() - f.canvasVertices;
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(worldVertices));
        if (f.canvasVertices) {
            glDisable(GL_DEPTH_TEST);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDrawArrays(GL_TRIANGLES, static_cast<GLint>(worldVertices), static_cast<GLsizei>(f.canvasVertices));
            glDisable(GL_BLEND);
            glEnable(GL_DEPTH_TEST);
        }
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, image.pixels.data());
        if (auto err = glGetError())
            throw std::runtime_error("OpenGL error " + std::to_string(err));
        auto p = image.pixels.data();
        for (int y = 0; y < h / 2; y++)
            std::swap_ranges(p + y * w * 4, p + (y + 1) * w * 4, p + (h - 1 - y) * w * 4);
        return image;
    }
};
} // namespace
std::unique_ptr<DovRHI> openGL() {
    auto g = std::make_unique<GL>();
    g->init();
    return g;
}
} // namespace Dov
