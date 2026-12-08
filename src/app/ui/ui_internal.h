#ifndef APP_UI_UI_INTERNAL_H
#define APP_UI_UI_INTERNAL_H

#include "ui.h"

typedef enum {
    UI_MENU_ITEM_SUBMENU,
    UI_MENU_ITEM_PARAMETER,
    UI_MENU_ITEM_CONFIRMATION,
    UI_MENU_ITEM_BACK,
} ui_menu_item_kind_t;

typedef struct {
    ui_menu_item_kind_t kind;
    const char *label;
    union {
        struct {
            ui_menu_id_t id;
            uint8_t footswitch;
        } menu;
        ui_parameter_id_t parameter;
        ui_confirmation_t confirmation;
    } target;
} ui_menu_item_t;

typedef struct {
    const char *title;
    const ui_menu_item_t *items;
    size_t count;
} ui_menu_t;

const ui_menu_t *ui_menu_definition(ui_menu_id_t menu);
const char *ui_menu_item_label(const ui_menu_item_t *item);
const char *ui_parameter_label(ui_parameter_id_t parameter);
const char *ui_confirmation_label(ui_confirmation_t confirmation);

#endif
