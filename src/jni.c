#include <android/native_window_jni.h>
#include <jni.h>
#include <stdio.h>
#include <string.h>

#include "common.h"
#include "event_loop.h"

JNIEXPORT jint JNI_OnLoad(JavaVM* vm, void* reserved) {
    UNUSED(vm); UNUSED(reserved);
    EventLoop_init();
    return JNI_VERSION_1_6;
}

void Java_shadertoy_app_ShaderToyLib_setShaderCode(JNIEnv *env, jclass class, jstring jcode) {
    UNUSED(class);
    if (jcode != NULL) {
        const char *code = (*env)->GetStringUTFChars(env, jcode, NULL);
        EventLoop_set_shader_code(code);
        (*env)->ReleaseStringUTFChars(env, jcode, code);
    } else {
        EventLoop_set_shader_code(NULL);
    }
}

void Java_shadertoy_app_ShaderToyLib_setSurface(JNIEnv *env, jclass class, jobject surface) {
    UNUSED(class);
    if (surface != NULL) {
        ANativeWindow *window = ANativeWindow_fromSurface(env, surface);
        EventLoop_set_surface(window);
        // The underneath code calls ANativeWindow_release for the previous window
    } else {
        EventLoop_set_surface(NULL);
    }
}

void Java_shadertoy_app_ShaderToyLib_resetSimulation(JNIEnv *env, jclass class) {
    UNUSED(class); UNUSED(env);
    EventLoop_reset_simulation();
}

void Java_shadertoy_app_ShaderToyLib_updateMouse(
    JNIEnv *env, jclass class,
    jfloat   current_x,    jfloat   current_y,
    jfloat   last_click_x, jfloat   last_click_y,
    jboolean is_pressed,   jboolean is_clicked)
{
    UNUSED(class); UNUSED(env);
    EventLoop_updateMouse((MouseData) {
       .current_x    = current_x,
       .current_y    = current_y,
       .last_click_x = last_click_x,
       .last_click_y = last_click_y,
       .is_pressed   = is_pressed,
       .is_clicked   = is_clicked
    });
}
