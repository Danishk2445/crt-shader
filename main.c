#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <errno.h>
#include <libgen.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char *read_text_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open %s: %s\n", path, strerror(errno)); return NULL; }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)n + 1);
    if (!buf) { fclose(f); return NULL; }
    if (fread(buf, 1, (size_t)n, f) != (size_t)n) { free(buf); fclose(f); return NULL; }
    buf[n] = '\0';
    fclose(f);
    return buf;
}

static GLuint compile_shader(GLenum type, const char *src, const char *label) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetShaderInfoLog(s, sizeof log, NULL, log);
        fprintf(stderr, "%s compile error:\n%s\n", label, log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

static GLuint make_program(const char *vert_src, const char *frag_src) {
    GLuint vs = compile_shader(GL_VERTEX_SHADER, vert_src, "vertex shader");
    if (!vs) return 0;
    GLuint fs = compile_shader(GL_FRAGMENT_SHADER, frag_src, "fragment shader");
    if (!fs) { glDeleteShader(vs); return 0; }

    GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetProgramInfoLog(p, sizeof log, NULL, log);
        fprintf(stderr, "program link error:\n%s\n", log);
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

static int g_fb_w = 0, g_fb_h = 0;
static void fb_resize(GLFWwindow *w, int width, int height) {
    (void)w;
    g_fb_w = width; g_fb_h = height;
    glViewport(0, 0, width, height);
}

static void key_cb(GLFWwindow *w, int key, int scancode, int action, int mods) {
    (void)scancode; (void)mods;
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
        glfwSetWindowShouldClose(w, GLFW_TRUE);
}

// Resolve a sibling file (vert/frag) next to the executable so the program
// runs no matter what the cwd is.
static void exe_sibling_path(const char *argv0, const char *name, char *out, size_t cap) {
    char buf[4096];
    ssize_t n = readlink("/proc/self/exe", buf, sizeof buf - 1);
    if (n <= 0) {
        // fallback: argv0
        snprintf(buf, sizeof buf, "%s", argv0 ? argv0 : "");
        n = (ssize_t)strlen(buf);
    }
    buf[n] = '\0';
    char copy[4096];
    snprintf(copy, sizeof copy, "%s", buf);
    char *dir = dirname(copy);
    snprintf(out, cap, "%s/%s", dir, name);
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <image-path>\n", argv[0]);
        return 2;
    }
    const char *img_path = argv[1];

    stbi_set_flip_vertically_on_load(1);
    int iw = 0, ih = 0, ich = 0;
    unsigned char *pixels = stbi_load(img_path, &iw, &ih, &ich, 4);
    if (!pixels) {
        fprintf(stderr, "failed to load image '%s': %s\n", img_path, stbi_failure_reason());
        return 1;
    }

    // GLEW resolves GL via GLX, so force the X11 backend even on Wayland sessions.
#ifdef GLFW_PLATFORM
    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
#endif
    if (!glfwInit()) {
        fprintf(stderr, "glfwInit failed\n");
        stbi_image_free(pixels);
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

    // Initial window: image size, but capped to ~85% of the primary monitor.
    int ww = iw, wh = ih;
    GLFWmonitor *mon = glfwGetPrimaryMonitor();
    if (mon) {
        const GLFWvidmode *vm = glfwGetVideoMode(mon);
        if (vm) {
            int max_w = (int)(vm->width  * 0.85);
            int max_h = (int)(vm->height * 0.85);
            double s = 1.0;
            if (ww > max_w) s = (double)max_w / ww;
            if ((int)(wh * s) > max_h) s = (double)max_h / wh;
            ww = (int)(ww * s);
            wh = (int)(wh * s);
            if (ww < 320) ww = 320;
            if (wh < 240) wh = 240;
        }
    }

    GLFWwindow *win = glfwCreateWindow(ww, wh, "CRT Viewer", NULL, NULL);
    if (!win) {
        fprintf(stderr, "glfwCreateWindow failed\n");
        glfwTerminate();
        stbi_image_free(pixels);
        return 1;
    }
    glfwMakeContextCurrent(win);
    glfwSwapInterval(1);
    glfwSetFramebufferSizeCallback(win, fb_resize);
    glfwSetKeyCallback(win, key_cb);

    glewExperimental = GL_TRUE;
    GLenum gerr = glewInit();
    if (gerr != GLEW_OK) {
        fprintf(stderr, "glewInit failed: %s\n", glewGetErrorString(gerr));
        glfwDestroyWindow(win); glfwTerminate(); stbi_image_free(pixels);
        return 1;
    }
    glGetError(); // swallow benign error from glewExperimental

    // Texture
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, iw, ih, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    stbi_image_free(pixels);

    // Shaders
    char vpath[4096], fpath[4096];
    exe_sibling_path(argv[0], "crt.vert", vpath, sizeof vpath);
    exe_sibling_path(argv[0], "crt.frag", fpath, sizeof fpath);
    char *vsrc = read_text_file(vpath);
    char *fsrc = read_text_file(fpath);
    if (!vsrc || !fsrc) {
        fprintf(stderr, "could not read shader files next to executable (%s, %s)\n", vpath, fpath);
        free(vsrc); free(fsrc);
        glDeleteTextures(1, &tex); glfwDestroyWindow(win); glfwTerminate();
        return 1;
    }
    GLuint prog = make_program(vsrc, fsrc);
    free(vsrc); free(fsrc);
    if (!prog) {
        glDeleteTextures(1, &tex); glfwDestroyWindow(win); glfwTerminate();
        return 1;
    }

    GLint uTex        = glGetUniformLocation(prog, "uTex");
    GLint uResolution = glGetUniformLocation(prog, "uResolution");
    GLint uImageSize  = glGetUniformLocation(prog, "uImageSize");
    GLint uTime       = glGetUniformLocation(prog, "uTime");

    GLuint vao = 0;
    glGenVertexArrays(1, &vao);

    glfwGetFramebufferSize(win, &g_fb_w, &g_fb_h);
    glViewport(0, 0, g_fb_w, g_fb_h);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

    while (!glfwWindowShouldClose(win)) {
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(prog);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex);
        if (uTex        >= 0) glUniform1i(uTex, 0);
        if (uResolution >= 0) glUniform2f(uResolution, (float)g_fb_w, (float)g_fb_h);
        if (uImageSize  >= 0) glUniform2f(uImageSize, (float)iw, (float)ih);
        if (uTime       >= 0) glUniform1f(uTime, (float)glfwGetTime());

        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        glfwSwapBuffers(win);
        glfwPollEvents();
    }

    glDeleteVertexArrays(1, &vao);
    glDeleteProgram(prog);
    glDeleteTextures(1, &tex);
    glfwDestroyWindow(win);
    glfwTerminate();
    return 0;
}
