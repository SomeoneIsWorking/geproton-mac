/* OpenGL calls whose argument is a pointer, or an offset while a buffer is bound: arrays, indices and pixels, each
   both ways, with offsets past 64K. Args: none. Exit 0 if every picture and pixel is right.
   Worth running in 32 bits, where an arm64 Wine for macOS has to move the pointers and leave the offsets. */
#include <windows.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <stdio.h>
#include <string.h>
#define SIDE 64
#define FAR_IN 0x20000
#define GET(type, name) type name = (type)(void *)wglGetProcAddress(#name)
static const float corners[] = { -1, -1, 1, -1, -1, 1, 1, 1 };
static const unsigned short order[] = { 0, 1, 2, 2, 1, 3 };
static unsigned int pixels[SIDE * SIDE], back[SIDE * SIDE];
static int failed;
static void check(const char *what, const unsigned int *got, unsigned int wanted)
{
    int i, wrong = 0;
    for (i = 0; i < SIDE * SIDE; i++) wrong += got[i] != wanted;
    printf("%s: %s (%d wrong, GL error %#x)\n", what, wrong ? "WRONG" : "ok", wrong, glGetError());
    failed |= wrong != 0;
}
static void picture(const char *what, unsigned int wanted)
{
    memset(back, 0x55, sizeof(back));
    glReadPixels(0, 0, SIDE, SIDE, GL_RGBA, GL_UNSIGNED_BYTE, back);
    check(what, back, wanted);
    glClear(GL_COLOR_BUFFER_BIT);
}
int main(void)
{
    PIXELFORMATDESCRIPTOR format = { sizeof(format), 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32 };
    HWND window = CreateWindowA("static", "", WS_POPUP | WS_VISIBLE, 0, 0, SIDE, SIDE, 0, 0, 0, 0);
    HDC dc = GetDC(window);
    GLuint buffers[3], texture, color, frame;
    const void *starts[2] = { (void *)FAR_IN, (void *)(FAR_IN + 6) };
    GLsizei counts[2] = { 3, 3 };
    char *mapped;
    int i;
    SetPixelFormat(dc, ChoosePixelFormat(dc, &format), &format);
    wglMakeCurrent(dc, wglCreateContext(dc));
    printf("%s, %s\n", glGetString(GL_VENDOR), glGetString(GL_VERSION));
    GET(PFNGLGENBUFFERSPROC, glGenBuffers);
    GET(PFNGLBINDBUFFERPROC, glBindBuffer);
    GET(PFNGLBUFFERDATAPROC, glBufferData);
    GET(PFNGLBUFFERSUBDATAPROC, glBufferSubData);
    GET(PFNGLMAPBUFFERPROC, glMapBuffer);
    GET(PFNGLUNMAPBUFFERPROC, glUnmapBuffer);
    GET(PFNGLMULTIDRAWELEMENTSPROC, glMultiDrawElements);
    GET(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers);
    GET(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer);
    GET(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D);
    if (!glGenBuffers || !glGenFramebuffers) return printf("no context\n"), 1;
    glGenTextures(1, &color);
    glBindTexture(GL_TEXTURE_2D, color);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, SIDE, SIDE, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glGenFramebuffers(1, &frame);
    glBindFramebuffer(GL_FRAMEBUFFER, frame);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glViewport(0, 0, SIDE, SIDE);
    glEnableClientState(GL_VERTEX_ARRAY);
    glGenBuffers(3, buffers);

    glVertexPointer(2, GL_FLOAT, 0, corners);
    glColor3ub(255, 0, 0);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    picture("client array", 0xff0000ff);
    glColor3ub(0, 255, 0);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, order);
    picture("client array, client indices", 0xff00ff00);

    glBindBuffer(GL_ARRAY_BUFFER, buffers[0]);
    glBufferData(GL_ARRAY_BUFFER, FAR_IN + sizeof(corners), NULL, GL_STATIC_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, FAR_IN, sizeof(corners), corners);
    glVertexPointer(2, GL_FLOAT, 0, (void *)FAR_IN);
    glColor3ub(0, 0, 255);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, order);
    picture("buffer, client indices", 0xffff0000);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffers[1]);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, FAR_IN + sizeof(order), NULL, GL_STATIC_DRAW);
    mapped = glMapBuffer(GL_ELEMENT_ARRAY_BUFFER, GL_WRITE_ONLY);
    if (mapped) memcpy(mapped + FAR_IN, order, sizeof(order));
    glUnmapBuffer(GL_ELEMENT_ARRAY_BUFFER);
    glColor3ub(255, 255, 0);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, (void *)FAR_IN);
    picture("buffer, mapped index buffer", 0xff00ffff);
    glColor3ub(255, 0, 255);
    glMultiDrawElements(GL_TRIANGLES, counts, GL_UNSIGNED_SHORT, starts, 2);
    picture("several draws at once", 0xffff00ff);

    for (i = 0; i < SIDE * SIDE; i++) pixels[i] = 0xff112233;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, SIDE, SIDE, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, back);
    check("client pixels", back, 0xff112233);
    for (i = 0; i < SIDE * SIDE; i++) pixels[i] = 0xff445566;
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, buffers[2]);
    glBufferData(GL_PIXEL_UNPACK_BUFFER, FAR_IN + sizeof(pixels), NULL, GL_STREAM_DRAW);
    glBufferSubData(GL_PIXEL_UNPACK_BUFFER, FAR_IN, sizeof(pixels), pixels);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, SIDE, SIDE, GL_RGBA, GL_UNSIGNED_BYTE, (void *)FAR_IN);
    glBufferData(GL_PIXEL_UNPACK_BUFFER, FAR_IN + sizeof(pixels), NULL, GL_STREAM_DRAW);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, buffers[2]);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, (void *)FAR_IN);
    mapped = glMapBuffer(GL_PIXEL_PACK_BUFFER, GL_READ_ONLY);
    memset(back, 0x55, sizeof(back));
    if (mapped) memcpy(back, mapped + FAR_IN, sizeof(back));
    glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
    check("pixels through a buffer both ways", back, 0xff445566);
    return failed;
}
