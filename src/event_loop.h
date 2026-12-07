#ifndef EVENT_LOOP_H
#define EVENT_LOOP_H

#include "mouse.h"
#include "native_surface.h"

void EventLoop_init(void);
void EventLoop_set_shader_code(const char *code);
void EventLoop_set_surface(NativeSurface surface);
void EventLoop_reset_simulation(void);
void EventLoop_updateMouse(MouseData data);

#endif // EVENT_LOOP_H
