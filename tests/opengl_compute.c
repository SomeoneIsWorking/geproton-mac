/* A compute shader (OpenGL 4.3) in a 4.6 core context, which macOS's own OpenGL has not. Args: none.
   Exit 0 if every number it wrote is right. Run it with WINEDLLPATH_PREPEND=<runner>/lib/winemetalgl. */
#include <windows.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <stdio.h>
#define COUNT 1024
#define GET(type, name) type name = (type)(void *)wglGetProcAddress(#name)
typedef HGLRC(WINAPI *ContextProc)(HDC, HGLRC, const int *);
int main(void)
{
    static const char *source = "#version 460\nlayout(local_size_x = 64) in;\n"
                                "layout(std430, binding = 0) buffer Numbers { uint n[]; };\n"
                                "void main() { uint i = gl_GlobalInvocationID.x; n[i] = i * i + 7u; }\n";
    static const int wanted[] = { 0x2091, 4, 0x2092, 6, 0x9126, 1, 0 }; /* 4.6 core */
    PIXELFORMATDESCRIPTOR format = { sizeof(format), 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32 };
    HWND window = CreateWindowA("static", "", WS_POPUP, 0, 0, 64, 64, 0, 0, 0, 0);
    HDC dc = GetDC(window);
    HGLRC first, context;
    GLuint shader, program, buffer, got[COUNT];
    GLint linked = 0;
    int i, wrong = 0;
    SetPixelFormat(dc, ChoosePixelFormat(dc, &format), &format);
    first = wglCreateContext(dc);
    wglMakeCurrent(dc, first);
    printf("%s, %s\n", glGetString(GL_VENDOR), glGetString(GL_VERSION));
    GET(ContextProc, wglCreateContextAttribsARB);
    if (!wglCreateContextAttribsARB || !(context = wglCreateContextAttribsARB(dc, 0, wanted))) return printf("no 4.6 context\n"), 1;
    wglMakeCurrent(dc, context);
    printf("%s, %s, %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER), glGetString(GL_SHADING_LANGUAGE_VERSION));
    GET(PFNGLCREATESHADERPROC, glCreateShader);
    GET(PFNGLSHADERSOURCEPROC, glShaderSource);
    GET(PFNGLCOMPILESHADERPROC, glCompileShader);
    GET(PFNGLCREATEPROGRAMPROC, glCreateProgram);
    GET(PFNGLATTACHSHADERPROC, glAttachShader);
    GET(PFNGLLINKPROGRAMPROC, glLinkProgram);
    GET(PFNGLGETPROGRAMIVPROC, glGetProgramiv);
    GET(PFNGLUSEPROGRAMPROC, glUseProgram);
    GET(PFNGLCREATEBUFFERSPROC, glCreateBuffers);
    GET(PFNGLNAMEDBUFFERSTORAGEPROC, glNamedBufferStorage);
    GET(PFNGLBINDBUFFERBASEPROC, glBindBufferBase);
    GET(PFNGLDISPATCHCOMPUTEPROC, glDispatchCompute);
    GET(PFNGLMEMORYBARRIERPROC, glMemoryBarrier);
    GET(PFNGLGETNAMEDBUFFERSUBDATAPROC, glGetNamedBufferSubData);
    shader = glCreateShader(GL_COMPUTE_SHADER);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    program = glCreateProgram();
    glAttachShader(program, shader);
    glLinkProgram(program);
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) return printf("the shader did not link\n"), 1;
    glUseProgram(program);
    glCreateBuffers(1, &buffer);
    glNamedBufferStorage(buffer, sizeof(got), NULL, 0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, buffer);
    glDispatchCompute(COUNT / 64, 1, 1);
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    glGetNamedBufferSubData(buffer, 0, sizeof(got), got);
    for (i = 0; i < COUNT; i++) wrong += got[i] != (GLuint)(i * i + 7);
    printf("%d of %d numbers wrong, GL error %#x\n", wrong, COUNT, glGetError());
    return wrong != 0;
}
