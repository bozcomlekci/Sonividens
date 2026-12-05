#pragma once

#ifdef _WIN32
#include <windows.h>
#include <GL/gl.h>
#define SONIVIDENS_GL_APIENTRY WINAPI
#else
#include <GL/gl.h>
#define SONIVIDENS_GL_APIENTRY
#endif

#include <cstddef>
#include <cstdint>

namespace sonividens::render::gl {

// GL types (if not already defined)
typedef char GLchar;
typedef ptrdiff_t GLintptr;
typedef ptrdiff_t GLsizeiptr;

// GL constants
#define GL_FRAGMENT_SHADER                0x8B30
#define GL_VERTEX_SHADER                  0x8B31
#define GL_COMPILE_STATUS                 0x8B81
#define GL_LINK_STATUS                    0x8B82
#define GL_INFO_LOG_LENGTH                0x8B84
#define GL_ARRAY_BUFFER                   0x8892
#define GL_STATIC_DRAW                    0x88E4
#define GL_DYNAMIC_DRAW                   0x88E8
#define GL_PROGRAM_POINT_SIZE             0x8642
#define GL_POINT_SPRITE                   0x8861
#define GL_CLAMP_TO_EDGE                  0x812F
#define GL_R8                             0x8229

// Function pointer types
typedef GLuint (SONIVIDENS_GL_APIENTRY * PFNGLCREATEPROGRAMPROC) (void);
typedef GLuint (SONIVIDENS_GL_APIENTRY * PFNGLCREATESHADERPROC) (GLenum type);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLSHADERSOURCEPROC) (GLuint shader, GLsizei count, const GLchar* const* string, const GLint* length);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLCOMPILESHADERPROC) (GLuint shader);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLGETSHADERIVPROC) (GLuint shader, GLenum pname, GLint* params);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLGETSHADERINFOLOGPROC) (GLuint shader, GLsizei bufSize, GLsizei* length, GLchar* infoLog);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLATTACHSHADERPROC) (GLuint program, GLuint shader);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLLINKPROGRAMPROC) (GLuint program);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLGETPROGRAMIVPROC) (GLuint program, GLenum pname, GLint* params);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLGETPROGRAMINFOLOGPROC) (GLuint program, GLsizei bufSize, GLsizei* length, GLchar* infoLog);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLUSEPROGRAMPROC) (GLuint program);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLGENVERTEXARRAYSPROC) (GLsizei n, GLuint* arrays);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLBINDVERTEXARRAYPROC) (GLuint array);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLGENBUFFERSPROC) (GLsizei n, GLuint* buffers);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLBINDBUFFERPROC) (GLenum target, GLuint buffer);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLBUFFERDATAPROC) (GLenum target, GLsizeiptr size, const void* data, GLenum usage);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLVERTEXATTRIBPOINTERPROC) (GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void* pointer);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLENABLEVERTEXATTRIBARRAYPROC) (GLuint index);
typedef GLint (SONIVIDENS_GL_APIENTRY * PFNGLGETUNIFORMLOCATIONPROC) (GLuint program, const GLchar* name);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLUNIFORM1FPROC) (GLint location, GLfloat v0);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLUNIFORM2FPROC) (GLint location, GLfloat v0, GLfloat v1);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLUNIFORM1FVPROC) (GLint location, GLsizei count, const GLfloat* value);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLUNIFORM3FPROC) (GLint location, GLfloat v0, GLfloat v1, GLfloat v2);
typedef void (SONIVIDENS_GL_APIENTRY * PFNGLUNIFORMMATRIX3FVPROC) (GLint location, GLsizei count, GLboolean transpose, const GLfloat* value);

// Function pointers
extern PFNGLCREATEPROGRAMPROC glCreateProgram;
extern PFNGLCREATESHADERPROC glCreateShader;
extern PFNGLSHADERSOURCEPROC glShaderSource;
extern PFNGLCOMPILESHADERPROC glCompileShader;
extern PFNGLGETSHADERIVPROC glGetShaderiv;
extern PFNGLGETSHADERINFOLOGPROC glGetShaderInfoLog;
extern PFNGLATTACHSHADERPROC glAttachShader;
extern PFNGLLINKPROGRAMPROC glLinkProgram;
extern PFNGLGETPROGRAMIVPROC glGetProgramiv;
extern PFNGLGETPROGRAMINFOLOGPROC glGetProgramInfoLog;
extern PFNGLUSEPROGRAMPROC glUseProgram;
extern PFNGLGENVERTEXARRAYSPROC glGenVertexArrays;
extern PFNGLBINDVERTEXARRAYPROC glBindVertexArray;
extern PFNGLGENBUFFERSPROC glGenBuffers;
extern PFNGLBINDBUFFERPROC glBindBuffer;
extern PFNGLBUFFERDATAPROC glBufferData;
extern PFNGLVERTEXATTRIBPOINTERPROC glVertexAttribPointer;
extern PFNGLENABLEVERTEXATTRIBARRAYPROC glEnableVertexAttribArray;
extern PFNGLGETUNIFORMLOCATIONPROC glGetUniformLocation;
extern PFNGLUNIFORM1FPROC glUniform1f;
extern PFNGLUNIFORM2FPROC glUniform2f;
extern PFNGLUNIFORM1FVPROC glUniform1fv;
extern PFNGLUNIFORM3FPROC glUniform3f;
extern PFNGLUNIFORMMATRIX3FVPROC glUniformMatrix3fv;

bool init_gl_functions();

} // namespace sonividens::render::gl
