#ifndef MOUSE_H
#define MOUSE_H

typedef struct {
    float current_x,    current_y;
    float last_click_x, last_click_y;
    bool is_pressed;
    bool is_clicked;
} MouseData;

#define DEFAULT_MOUSE_DATA ((MouseData) { .current_x = 0.5f, .current_y = 0.5f, .last_click_x = 0.5f, .last_click_y = 0.5f })

#endif // MOUSE_H
