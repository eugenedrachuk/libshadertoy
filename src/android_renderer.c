#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/native_window.h>
#include <assert.h>
#include <string.h>
#include <time.h>

#include "common.h"
#include "log.h"
#include "renderer.h"
#include "time_provider.h"


typedef struct { float pos[2]; } VertexData[6];


static ANativeWindow *g_window = NULL;
static int32_t g_original_window_width  = 0;
static int32_t g_original_window_height = 0;

static enum AHardwareBuffer_Format g_format  = 0;

static const char *g_shader_code    = NULL;
static GLuint      g_shader_program = 0;
static bool        g_shader_dirty   = false;

static GLint g_uniform_iResolution = -1;
static GLint g_uniform_iTime       = -1;
static GLint g_uniform_iTimeDelta  = -1;
static GLint g_uniform_iFrameRate  = -1;
static GLint g_uniform_iFrame      = -1;
static GLint g_uniform_iMouse      = -1;
static GLint g_uniform_iDate       = -1;

static EGLDisplay g_display = NULL;
static EGLConfig  g_config  = NULL;
static EGLContext g_context = NULL;
static EGLSurface g_surface = NULL;

static bool g_is_context_initialized = false;

#define TARGET_FRAMERATE 60
#define TARGET_FRAME_TIME (1.f / 60)
static GLint g_frame_count = 0;
static float g_framerate_window[TARGET_FRAMERATE] = {0};

static int32_t g_width  = 0;
static int32_t g_height = 0;

#define DEFAULT_SCALE_FACTOR 2.f
static float g_scale_factor = DEFAULT_SCALE_FACTOR;


static void create_context(void);
static void destroy_context(void);
static void init_context_if_needed(void);

static void create_surface(void);
static void destroy_surface(void);

static void scale_window(void);
static void update_surface_dimensions(void);
static void use_shader_code(void);

static void tick_framerate(void);
static float get_framerate(void);

static const char *egl_error_name(EGLint error);
#define LAST_EGL_ERROR egl_error_name(eglGetError())


void Renderer_init(void) {
    LOG_INFO("Renderer_init");

    { // init EGLDisplay
        g_display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        assert(g_display != NULL);
        assert(eglInitialize(g_display, NULL, NULL));
    }
    { // init EGLConfig
        const EGLint attrib_list[] = {
            /* EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, */
            EGL_SURFACE_TYPE,    EGL_WINDOW_BIT,
            EGL_BLUE_SIZE,       8,
            EGL_GREEN_SIZE,      8,
            EGL_RED_SIZE,        8,
            EGL_NONE,
        };
        EGLint num_config = 0;
        assert(eglChooseConfig(g_display, attrib_list, &g_config, 1, &num_config));
        assert(g_config != NULL);
        assert(num_config == 1);
    }
    { // get format
        EGLint format;
        assert(eglGetConfigAttrib(g_display, g_config, EGL_NATIVE_VISUAL_ID, &format));
        g_format = format;
    }

    create_context();
}

void Renderer_set_shader_code(char *code) {
    UNUSED(code);
    LOG_INFO("Renderer.set_shader_code");
    g_shader_code = code;
    g_shader_dirty = true;
    use_shader_code();
    update_surface_dimensions();
}

void Renderer_set_surface(NativeSurface surface) {
    ANativeWindow *window = surface;
    LOG_INFO("Renderer.set_surface: window = %p, g_window = %p", window, g_window);

    if (g_window == window) {
        return;
    }
    if (g_window != NULL) {
        ANativeWindow_release(g_window);
    }
    g_window = window;
    destroy_surface();
    if (g_window == NULL) {
        return;
    }

    {
        g_original_window_width  = ANativeWindow_getWidth(window);
        g_original_window_height = ANativeWindow_getHeight(window);
        scale_window();
    }

    create_surface();
    assert(eglMakeCurrent(g_display, g_surface, g_surface, g_context));

    init_context_if_needed();
    use_shader_code();
    update_surface_dimensions();
}

bool Renderer_can_draw(void) {
    return g_shader_program != 0 && g_surface != NULL;
}

void Renderer_draw(MouseData mouse_data) {
    if (g_frame_count > 0) {
        float now = get_time();
        float prev_time = now - time_delta;
        if ((int) now != (int) prev_time) {
            LOG_VERB("Renderer_draw: framerate=%f", get_framerate());
            if (get_framerate() < 24.f) {
                g_scale_factor += 1.f;
                scale_window();
            }
        }
    }

    glUniform1f(g_uniform_iTime,      get_time());
    glUniform1f(g_uniform_iTimeDelta, (g_frame_count > 0) ? time_delta : TARGET_FRAME_TIME);
    glUniform1f(g_uniform_iFrameRate, get_framerate());
    glUniform1f(g_uniform_iFrame,     g_frame_count);
    glUniform1f(g_uniform_iFrameRate, get_framerate());
    glUniform4f(g_uniform_iDate,      2026, 1, 1, get_time());

    glUniform4f(
            g_uniform_iMouse,
            mouse_data.current_x * g_width, mouse_data.current_y * g_height,
            (mouse_data.is_pressed ? 1.f : -1.f) * mouse_data.last_click_x * g_width,
            (mouse_data.is_clicked ? 1.f : -1.f) * mouse_data.last_click_y * g_height);

    glDrawArrays(GL_TRIANGLES, 0, 6);
    if (!eglSwapBuffers(g_display, g_surface)) {
        EGLint error = eglGetError();
        if (error == EGL_CONTEXT_LOST) {
            // I have no idea if this is correct way to handle context lost.
            // I couldn't get this error on any of my devices.
            LOG_WARN("Renderer_draw: context is lost! Trying to recreate...");
            destroy_context();
            create_context();
            create_surface();
        } else {
            LOG_WARN("Renderer_draw: cannot swap buffers error=%s", egl_error_name(error));
            destroy_surface();
        }
    }

    g_frame_count++;
    tick_time_delta();
    tick_framerate();
}

void Renderer_reset_stats(void) {
    g_scale_factor = DEFAULT_SCALE_FACTOR;
    g_frame_count = 0;
    memset(g_framerate_window, 0, sizeof(g_framerate_window));
}

static void create_context(void) {
    LOG_INFO("create_context");
    EGLint const attrib_list[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    g_context = eglCreateContext(g_display, g_config, NULL, attrib_list);
    assert(g_context != NULL);
}

static void destroy_context(void) {
    LOG_INFO("destroy_context");
    if (g_surface != NULL) {
        destroy_surface();
    }
    if (!eglDestroyContext(g_display, g_context)) {
        LOG_WARN("destroy_context: cannot destroy context error=%s", LAST_EGL_ERROR);
    }
    g_is_context_initialized = false;
    g_context = NULL;
}

static void init_context_if_needed(void) {
    if (g_is_context_initialized) return;
    g_is_context_initialized = true;
    LOG_INFO("init_context_if_needed");

    {
        GLuint vertex_buffer;
        glGenBuffers(1, &vertex_buffer);
        glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer);

        // (-1.0, +1.0) ... (+1.0, +1.0)
        // .                           .
        // .                           .
        // .                           .
        // (-1.0, -1.0) ... (+1.0, -1.0)
        VertexData data = {
            { -1.0f, -1.0f },
            { -1.0f, +1.0f },
            { +1.0f, +1.0f },

            { -1.0f, -1.0f },
            { +1.0f, +1.0f },
            { +1.0f, -1.0f },
        };
        glBufferData(GL_ARRAY_BUFFER, sizeof(VertexData), data, GL_STATIC_DRAW);
    }
    {
        GLuint vao;
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, (void*) 0);
    }

    LOG_INFO("OpenGL info:\n");
    LOG_INFO("  Vendor: %s\n",                   glGetString(GL_VENDOR));
    LOG_INFO("  Renderer: %s\n",                 glGetString(GL_RENDERER));
    LOG_INFO("  Version: %s\n",                  glGetString(GL_VERSION));
    LOG_INFO("  Shading language version: %s\n", glGetString(GL_SHADING_LANGUAGE_VERSION));

#if 0
    GLint extensions_num = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &extensions_num);
    LOG_INFO("  Extensions(%d):\n", extensions_num);
    for (GLint i = 0; i < extensions_num; ++i) {
        LOG_INFO("    - %s\n", glGetStringi(GL_EXTENSIONS, (GLuint) i));
    }
#endif
}

static void create_surface(void) {
    g_surface = eglCreateWindowSurface(g_display, g_config, g_window, NULL);
    assert(g_surface != NULL);
}

static void destroy_surface(void) {
    if (g_surface != NULL) {
        if (!eglDestroySurface(g_display, g_surface)) {
            LOG_WARN("destroy_surface: cannot destroy surface error=%s", LAST_EGL_ERROR);
        }
        g_surface = NULL;
    }
}

static void scale_window() {
    assert(g_window != NULL);

    float factor = g_scale_factor;
    g_width  = (int32_t) (g_original_window_width  / factor);
    g_height = (int32_t) (g_original_window_height / factor);
    if (g_width  <= 0) g_width  = 1;
    if (g_height <= 0) g_height = 1;
    assert(ANativeWindow_setBuffersGeometry(g_window, g_width, g_height, g_format) == 0);

    update_surface_dimensions();
}

static void update_surface_dimensions(void) {
    if (g_surface == NULL) return;

    LOG_INFO("update_surface_dimensions: g_width=%d, g_height=%d", g_width, g_height);
    glViewport(0, 0, g_width, g_height);
    glUniform3f(g_uniform_iResolution, g_width, g_height, 1.f);
}

static void tick_framerate(void) {
    size_t size = ARRAY_SIZE(g_framerate_window);
    if (size > (size_t) g_frame_count) {
        size = g_frame_count;
    }
    if (size <= 0) return;

    for (size_t i = size - 1; i > 0; i--) {
        g_framerate_window[i] = g_framerate_window[i - 1];
    }
    g_framerate_window[0] = time_delta;
}

static float get_framerate(void) {
    size_t size = ARRAY_SIZE(g_framerate_window);
    if (size > (size_t) g_frame_count) {
        size = g_frame_count;
    }
    if (size <= 0) return 1.f / TARGET_FRAME_TIME;

    float sum_time = 0.f;
    for (size_t i = 0; i < size; i++) {
        sum_time += g_framerate_window[i];
    }
    return size / sum_time;
}


static GLuint compile_shader_program(const char *code);

static void use_shader_code(void) {
    if (g_surface == NULL || !g_shader_dirty) return;

    if (g_shader_program != 0) {
        glDeleteProgram(g_shader_program);
        g_shader_program = 0;

        g_uniform_iResolution = -1;
        g_uniform_iTime       = -1;
        g_uniform_iTimeDelta  = -1;
        g_uniform_iFrameRate  = -1;
        g_uniform_iFrame      = -1;
        g_uniform_iMouse      = -1;
        g_uniform_iDate       = -1;
    }

    g_shader_program = compile_shader_program(g_shader_code);
    if (g_shader_program == 0) return;
    g_shader_dirty = false;

    glUseProgram(g_shader_program);

    g_uniform_iResolution = glGetUniformLocation(g_shader_program, "iResolution");
    g_uniform_iTime       = glGetUniformLocation(g_shader_program, "iTime");
    g_uniform_iTimeDelta  = glGetUniformLocation(g_shader_program, "iTimeDelta");
    g_uniform_iFrameRate  = glGetUniformLocation(g_shader_program, "iFrameRate");
    g_uniform_iFrame      = glGetUniformLocation(g_shader_program, "iFrame");
    g_uniform_iMouse      = glGetUniformLocation(g_shader_program, "iMouse");
    g_uniform_iDate       = glGetUniformLocation(g_shader_program, "iDate");
}


static const char *VERTEX_SHADER = ""
"#version 300 es\n"
"in vec2 pos;"
"void main() {"
"   gl_Position = vec4(pos.xy, 1.0, 1.0);"
"}";

static const char *FRAGMENT_SHADER_HEADER = ""
"#version 300 es\n"
"precision highp float;\n"
"precision highp int;\n"
"#define HW_PERFORMANCE 0\n"
"uniform vec3  iResolution;\n"
"uniform float iTime;\n"
"uniform float iTimeDelta;\n"
"uniform float iFrameRate;\n"
"uniform int   iFrame;\n"
"uniform vec4  iMouse;\n"
"uniform vec4  iDate;\n";

static const char *FRAGMENT_SHADER_FOOTER = "\n"
"out vec4 LIBSHADERTOY_FRAGMENT_COLOR;\n"
"void main() {\n"
"    mainImage(LIBSHADERTOY_FRAGMENT_COLOR, gl_FragCoord.xy);\n"
"}\n";

static GLuint compile_shader_program(const char *fragment_shader_code) {
    GLint status;
    GLchar info_log[1024];

    const char *vertex_src[] = { VERTEX_SHADER };
    GLuint vertex_shader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertex_shader, ARRAY_SIZE(vertex_src), vertex_src, NULL);
    glCompileShader(vertex_shader);
    glGetShaderiv(vertex_shader, GL_COMPILE_STATUS, &status);
    if (!status) {
        glGetShaderInfoLog(vertex_shader, sizeof(info_log), NULL, info_log);
        LOG_ERROR("Failed to compile vertex shader:\n%s", info_log);
        glDeleteShader(vertex_shader);
        return 0;
    }

    const char *fragment_src[] = { FRAGMENT_SHADER_HEADER, fragment_shader_code, FRAGMENT_SHADER_FOOTER };
    GLuint fragment_shader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragment_shader, ARRAY_SIZE(fragment_src), fragment_src, NULL);
    glCompileShader(fragment_shader);
    glGetShaderiv(fragment_shader, GL_COMPILE_STATUS, &status);
    if (!status) {
        glGetShaderInfoLog(fragment_shader, sizeof(info_log), NULL, info_log);
        LOG_ERROR("Failed to compile fragment shader:\n%s", info_log);
        glDeleteShader(vertex_shader);
        glDeleteShader(fragment_shader);
        return 0;
    }

    GLuint program = glCreateProgram();
    glAttachShader(program, vertex_shader);
    glAttachShader(program, fragment_shader);
    glLinkProgram(program);
    glGetProgramiv(program, GL_LINK_STATUS, &status);
    if (!status) {
        glGetProgramInfoLog(program, sizeof(info_log), NULL, info_log);
        LOG_ERROR("Failed to link program:\n%s", info_log);
        glDeleteProgram(program);
        program = 0;
    }

    glDeleteShader(vertex_shader);
    glDeleteShader(fragment_shader);

    return program;
}

static const char *egl_error_name(EGLint error) {
    switch (error) {
        case EGL_SUCCESS:             return "SUCCESS";
        case EGL_NOT_INITIALIZED:     return "NOT_INITIALIZED";
        case EGL_BAD_ACCESS:          return "BAD_ACCESS";
        case EGL_BAD_ALLOC:           return "BAD_ALLOC";
        case EGL_BAD_ATTRIBUTE:       return "BAD_ATTRIBUTE";
        case EGL_BAD_CONTEXT:         return "BAD_CONTEXT";
        case EGL_BAD_CONFIG:          return "BAD_CONFIG";
        case EGL_BAD_CURRENT_SURFACE: return "BAD_CURRENT_SURFACE";
        case EGL_BAD_DISPLAY:         return "BAD_DISPLAY";
        case EGL_BAD_SURFACE:         return "BAD_SURFACE";
        case EGL_BAD_MATCH:           return "BAD_MATCH";
        case EGL_BAD_PARAMETER:       return "BAD_PARAMETER";
        case EGL_BAD_NATIVE_PIXMAP:   return "BAD_NATIVE_PIXMAP";
        case EGL_BAD_NATIVE_WINDOW:   return "BAD_NATIVE_WINDOW";
        case EGL_CONTEXT_LOST:        return "CONTEXT_LOST";
    }
    return "NOT_EGL_ERROR";
}
