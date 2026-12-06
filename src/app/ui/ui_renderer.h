#ifndef APP_UI_UI_RENDERER_H
#define APP_UI_UI_RENDERER_H

#include "lib/graphics/canvas.h"
#include "ui.h"

/* Draws the current screen into the caller's cleared canvas. */
void ui_render(canvas_t *canvas, const ui_t *ui);

#endif
