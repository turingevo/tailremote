#pragma once

#include "tr_input.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct tr_input_x11 tr_input_x11_t;

tr_input_x11_t *tr_input_x11_create(const char *display_id);
void tr_input_x11_destroy(tr_input_x11_t *x);
void tr_input_x11_set_output(tr_input_x11_t *x, const char *display_id);
void tr_input_x11_mouse_move(tr_input_x11_t *x, double norm_x, double norm_y);
void tr_input_x11_mouse_button(tr_input_x11_t *x, uint32_t button_index, bool down);
void tr_input_x11_mouse_wheel(tr_input_x11_t *x, double dx, double dy);
void tr_input_x11_magnify(tr_input_x11_t *x, tr_magnify_phase_t phase,
                          bool has_pos, double norm_x, double norm_y, double amount);
void tr_input_x11_key(tr_input_x11_t *x, const char *dom_code, bool down, uint8_t mods);
void tr_input_x11_text(tr_input_x11_t *x, const char *utf8_text);
void tr_input_x11_release_all(tr_input_x11_t *x);
void tr_input_x11_set_idle_inhibit(tr_input_x11_t *x, bool active);

#ifdef __cplusplus
}
#endif
