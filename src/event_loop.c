#include <assert.h>
#include <stdbool.h>
#include <pthread.h>
#include <string.h>
#include <stdlib.h>

#include "common.h"
#include "event_loop.h"
#include "renderer.h"
#include "time_provider.h"

static pthread_mutex_t g_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  g_cond  = PTHREAD_COND_INITIALIZER;

static void mutex_lock(void);
static void mutex_unlock(void);
static void cond_signal(void);
static void cond_wait(void);


static char *g_code = NULL;
static NativeSurface g_surface = NULL;
static MouseData g_mouse_data = DEFAULT_MOUSE_DATA;

struct {
    bool code_dirty       : 1;
    bool surface_dirty    : 1;
    bool reset_simulation : 1;
} g_flags = {0};


static void* thread_routine(void *);

void EventLoop_init(void) {
    pthread_t thread;
    int res = pthread_create(&thread, NULL, thread_routine, NULL);
    assert(res == 0);
}

void EventLoop_set_shader_code(const char *code) {
    mutex_lock();
    {
        if (code == NULL && g_code == NULL) {
            goto exit;
        }
        if (code != NULL && g_code != NULL && strcmp(code, g_code) == 0) {
            goto exit;
        }
        if (g_code != NULL) {
            free(g_code);
            g_code = NULL;
        }
        if (code != NULL) {
            g_code = strdup(code);
            assert(g_code != NULL);
        } else {
            g_code = NULL;
        }
        g_flags.code_dirty = true;
        cond_signal();
    }
exit:
    mutex_unlock();
}

void EventLoop_set_surface(NativeSurface surface) {
    mutex_lock();
    {
        if (surface != g_surface) {
            g_surface = surface;
            g_flags.surface_dirty = true;
            cond_signal();
        }
    }
    mutex_unlock();
}

void EventLoop_reset_simulation(void) {
    mutex_lock();
    g_flags.reset_simulation = true;
    mutex_unlock();
}

void EventLoop_updateMouse(MouseData data) {
    mutex_lock();
    g_mouse_data = data;
    mutex_unlock();
}

static void *thread_routine(void * not_used) {
    UNUSED(not_used);

    Renderer_init();
    reset_time();

    while (true) {
        mutex_lock();
        while (true) {
            if (g_flags.code_dirty) {
                Renderer_set_shader_code(g_code);
            }
            if (g_flags.surface_dirty) {
                Renderer_set_surface(g_surface);
            }
            if (g_flags.reset_simulation) {
                Renderer_reset_stats();
                reset_time();
                g_mouse_data = DEFAULT_MOUSE_DATA;
            }
            memset(&g_flags, 0, sizeof(g_flags));

            if (Renderer_can_draw()) {
                break;
            } else {
                cond_wait();
            }
        }
        mutex_unlock();

        Renderer_draw(g_mouse_data);
    }
    return NULL;
}


static void mutex_lock(void) {
    assert(pthread_mutex_lock(&g_mutex) == 0);
}

static void mutex_unlock(void) {
    assert(pthread_mutex_unlock(&g_mutex) == 0);
}

static void cond_signal(void) {
    assert(pthread_cond_signal(&g_cond) == 0);
}

static void cond_wait(void) {
    assert(pthread_cond_wait(&g_cond, &g_mutex) == 0);
}
