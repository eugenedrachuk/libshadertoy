#ifndef RENDERER_H
#define RENDERER_H

#include "mouse.h"
#include "native_surface.h"

void Renderer_init(void);
void Renderer_set_shader_code(char *code);
void Renderer_set_surface(NativeSurface surface);
bool Renderer_can_draw(void);
void Renderer_draw(MouseData mouse_data);
void Renderer_reset_stats(void);

#endif // RENDERER_H
