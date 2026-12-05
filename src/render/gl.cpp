#include "render/gl.hpp"

#ifndef _WIN32
#include <GL/glx.h>
#endif

namespace sonividens::render::gl {

PFNGLCREATEPROGRAMPROC glCreateProgram = nullptr;
PFNGLCREATESHADERPROC glCreateShader = nullptr;
PFNGLSHADERSOURCEPROC glShaderSource = nullptr;
PFNGLCOMPILESHADERPROC glCompileShader = nullptr;
PFNGLGETSHADERIVPROC glGetShaderiv = nullptr;
PFNGLGETSHADERINFOLOGPROC glGetShaderInfoLog = nullptr;
PFNGLATTACHSHADERPROC glAttachShader = nullptr;
PFNGLLINKPROGRAMPROC glLinkProgram = nullptr;
PFNGLGETPROGRAMIVPROC glGetProgramiv = nullptr;
PFNGLGETPROGRAMINFOLOGPROC glGetProgramInfoLog = nullptr;
PFNGLUSEPROGRAMPROC glUseProgram = nullptr;
PFNGLGENVERTEXARRAYSPROC glGenVertexArrays = nullptr;
PFNGLBINDVERTEXARRAYPROC glBindVertexArray = nullptr;
PFNGLGENBUFFERSPROC glGenBuffers = nullptr;
PFNGLBINDBUFFERPROC glBindBuffer = nullptr;
PFNGLBUFFERDATAPROC glBufferData = nullptr;
PFNGLVERTEXATTRIBPOINTERPROC glVertexAttribPointer = nullptr;
PFNGLENABLEVERTEXATTRIBARRAYPROC glEnableVertexAttribArray = nullptr;
PFNGLGETUNIFORMLOCATIONPROC glGetUniformLocation = nullptr;
PFNGLUNIFORM1FPROC glUniform1f = nullptr;
PFNGLUNIFORM2FPROC glUniform2f = nullptr;
PFNGLUNIFORM1FVPROC glUniform1fv = nullptr;
PFNGLUNIFORM3FPROC glUniform3f = nullptr;
PFNGLUNIFORMMATRIX3FVPROC glUniformMatrix3fv = nullptr;

#ifdef _WIN32
template <typename T>
T load_gl_func(const char* name) {
    void* p = (void*)wglGetProcAddress(name);
    if (p == 0 || (p == (void*)0x1) || (p == (void*)0x2) || (p == (void*)0x3) || (p == (void*)-1)) {
        HMODULE module = GetModuleHandleA("opengl32.dll");
        p = (void*)GetProcAddress(module, name);
    }
    return (T)p;
}
#else
// Off Windows the render layer is only driven headlessly (tests/previews);
// GLX's loader also resolves entry points for EGL contexts under glvnd.
template <typename T>
T load_gl_func(const char* name) {
    return reinterpret_cast<T>(glXGetProcAddressARB(reinterpret_cast<const GLubyte*>(name)));
}
#endif

bool init_gl_functions() {
    glCreateProgram = load_gl_func<PFNGLCREATEPROGRAMPROC>("glCreateProgram");
    glCreateShader = load_gl_func<PFNGLCREATESHADERPROC>("glCreateShader");
    glShaderSource = load_gl_func<PFNGLSHADERSOURCEPROC>("glShaderSource");
    glCompileShader = load_gl_func<PFNGLCOMPILESHADERPROC>("glCompileShader");
    glGetShaderiv = load_gl_func<PFNGLGETSHADERIVPROC>("glGetShaderiv");
    glGetShaderInfoLog = load_gl_func<PFNGLGETSHADERINFOLOGPROC>("glGetShaderInfoLog");
    glAttachShader = load_gl_func<PFNGLATTACHSHADERPROC>("glAttachShader");
    glLinkProgram = load_gl_func<PFNGLLINKPROGRAMPROC>("glLinkProgram");
    glGetProgramiv = load_gl_func<PFNGLGETPROGRAMIVPROC>("glGetProgramiv");
    glGetProgramInfoLog = load_gl_func<PFNGLGETPROGRAMINFOLOGPROC>("glGetProgramInfoLog");
    glUseProgram = load_gl_func<PFNGLUSEPROGRAMPROC>("glUseProgram");
    glGenVertexArrays = load_gl_func<PFNGLGENVERTEXARRAYSPROC>("glGenVertexArrays");
    glBindVertexArray = load_gl_func<PFNGLBINDVERTEXARRAYPROC>("glBindVertexArray");
    glGenBuffers = load_gl_func<PFNGLGENBUFFERSPROC>("glGenBuffers");
    glBindBuffer = load_gl_func<PFNGLBINDBUFFERPROC>("glBindBuffer");
    glBufferData = load_gl_func<PFNGLBUFFERDATAPROC>("glBufferData");
    glVertexAttribPointer = load_gl_func<PFNGLVERTEXATTRIBPOINTERPROC>("glVertexAttribPointer");
    glEnableVertexAttribArray = load_gl_func<PFNGLENABLEVERTEXATTRIBARRAYPROC>("glEnableVertexAttribArray");
    glGetUniformLocation = load_gl_func<PFNGLGETUNIFORMLOCATIONPROC>("glGetUniformLocation");
    glUniform1f = load_gl_func<PFNGLUNIFORM1FPROC>("glUniform1f");
    glUniform2f = load_gl_func<PFNGLUNIFORM2FPROC>("glUniform2f");
    glUniform1fv = load_gl_func<PFNGLUNIFORM1FVPROC>("glUniform1fv");
    glUniform3f = load_gl_func<PFNGLUNIFORM3FPROC>("glUniform3f");
    glUniformMatrix3fv = load_gl_func<PFNGLUNIFORMMATRIX3FVPROC>("glUniformMatrix3fv");

    return glCreateProgram != nullptr;
}

} // namespace sonividens::render::gl
