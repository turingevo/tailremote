#pragma once

#include "tr_capture.h"

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef TAILREMOTE_HAS_X11

#include <X11/Xlib.h>

bool    tr_x11_init(void);
bool    tr_x11_available(void);
Display *tr_x11_open(void);
int     tr_x11_list_displays(Display *dpy, tr_display_t *out, int max_out);
bool    tr_x11_resolve_display(Display *dpy, const char *id, tr_display_t *out);

#else

static inline bool tr_x11_available(void) { return false; }
static inline int  tr_x11_list_displays(void *dpy, tr_display_t *out, int max_out) {
    (void)dpy; (void)out; (void)max_out;
    return -1;
}

#endif

#ifdef __cplusplus
}
#endif
