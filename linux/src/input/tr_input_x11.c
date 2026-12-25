#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "tr_input_x11.h"

#ifdef TAILREMOTE_HAS_X11

#include "x11/tr_x11.h"

#include <X11/Xlib.h>
#include <X11/XKBlib.h>
#include <X11/keysym.h>
#include <X11/extensions/XTest.h>

#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

extern uint32_t tr_input_dom_code_to_evdev(const char *code);

enum {
    TR_X11_KEY_LEFTCTRL = 29,
    TR_X11_KEYCODE_OFFSET = 8,
};

struct tr_input_x11 {
    pthread_mutex_t lock;
    Display        *dpy;
    int             screen;
    Window          root;
    char            target_id[64];
    tr_display_t    disp;
    int64_t         last_geom_ms;
    uint32_t        held_buttons;
    uint64_t        pressed_keys[4];
    bool            magnify_active;
    bool            magnify_ctrl;
    double          wheel_acc_x;
    double          wheel_acc_y;
    int             scratch_keycode;
    int             scratch_per;
    KeySym          scratch_orig[16];
};

static int64_t x11_now_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return (int64_t)ts.tv_sec * 1000LL + (int64_t)(ts.tv_nsec / 1000000LL);
}

static bool key_bitset_get(const uint64_t bits[4], uint32_t kc) {
    if (kc >= 256u) {
        return false;
    }
    return (bits[kc >> 6] & (1ULL << (kc & 63u))) != 0;
}

static void key_bitset_set(uint64_t bits[4], uint32_t kc, bool down) {
    if (kc >= 256u) {
        return;
    }
    uint64_t mask = 1ULL << (kc & 63u);
    if (down) {
        bits[kc >> 6] |= mask;
    } else {
        bits[kc >> 6] &= ~mask;
    }
}

static unsigned x11_button_for_dom(uint32_t button_index) {
    switch (button_index) {
    case 0: return 1u; /* left */
    case 1: return 2u; /* middle */
    case 2: return 3u; /* right */
    case 3: return 8u; /* back */
    case 4: return 9u; /* forward */
    default: return 0u;
    }
}

static void refresh_geom_locked(tr_input_x11_t *x, bool force) {
    int64_t now = x11_now_ms();
    if (!force && now - x->last_geom_ms < 1000) {
        return;
    }
    x->last_geom_ms = now;
    tr_display_t d;
    if (tr_x11_resolve_display(x->dpy, x->target_id, &d) && d.width > 0 && d.height > 0) {
        x->disp = d;
    }
}

static void release_all_locked(tr_input_x11_t *x) {
    bool any = false;
    for (uint32_t i = 0; i <= 4u; ++i) {
        if (x->held_buttons & (1u << i)) {
            unsigned btn = x11_button_for_dom(i);
            if (btn != 0u) {
                XTestFakeButtonEvent(x->dpy, btn, False, CurrentTime);
                any = true;
            }
        }
    }
    x->held_buttons = 0;

    for (uint32_t kc = 0; kc < 256u; ++kc) {
        if (key_bitset_get(x->pressed_keys, kc)) {
            XTestFakeKeyEvent(x->dpy, (KeyCode)(kc + TR_X11_KEYCODE_OFFSET), False, CurrentTime);
            key_bitset_set(x->pressed_keys, kc, false);
            any = true;
        }
    }
    if (x->magnify_ctrl) {
        XTestFakeKeyEvent(x->dpy, (KeyCode)(TR_X11_KEY_LEFTCTRL + TR_X11_KEYCODE_OFFSET),
                          False, CurrentTime);
        x->magnify_ctrl = false;
        any = true;
    }
    x->magnify_active = false;
    if (any) {
        XFlush(x->dpy);
    }
}

tr_input_x11_t *tr_input_x11_create(const char *display_id) {
    tr_x11_init();
    Display *dpy = tr_x11_open();
    if (!dpy) {
        return NULL;
    }
    int ev_base = 0, err_base = 0, major = 0, minor = 0;
    if (!XTestQueryExtension(dpy, &ev_base, &err_base, &major, &minor)) {
        XCloseDisplay(dpy);
        return NULL;
    }

    tr_input_x11_t *x = (tr_input_x11_t *)calloc(1, sizeof(*x));
    if (!x) {
        XCloseDisplay(dpy);
        return NULL;
    }
    if (pthread_mutex_init(&x->lock, NULL) != 0) {
        free(x);
        XCloseDisplay(dpy);
        return NULL;
    }
    x->dpy = dpy;
    x->screen = DefaultScreen(dpy);
    x->root = RootWindow(dpy, x->screen);
    if (display_id && display_id[0]) {
        snprintf(x->target_id, sizeof(x->target_id), "%s", display_id);
    }
    refresh_geom_locked(x, true);
    if (x->disp.width <= 0 || x->disp.height <= 0) {
        x->disp.x = 0;
        x->disp.y = 0;
        x->disp.width = DisplayWidth(dpy, x->screen);
        x->disp.height = DisplayHeight(dpy, x->screen);
    }
    return x;
}

void tr_input_x11_destroy(tr_input_x11_t *x) {
    if (!x) {
        return;
    }
    pthread_mutex_lock(&x->lock);
    release_all_locked(x);
    pthread_mutex_unlock(&x->lock);
    if (x->dpy) {
        XCloseDisplay(x->dpy);
        x->dpy = NULL;
    }
    pthread_mutex_destroy(&x->lock);
    free(x);
}

void tr_input_x11_set_output(tr_input_x11_t *x, const char *display_id) {
    if (!x) {
        return;
    }
    pthread_mutex_lock(&x->lock);
    if (display_id && display_id[0]) {
        snprintf(x->target_id, sizeof(x->target_id), "%s", display_id);
    } else {
        x->target_id[0] = '\0';
    }
    refresh_geom_locked(x, true);
    pthread_mutex_unlock(&x->lock);
}

static void move_locked(tr_input_x11_t *x, double norm_x, double norm_y) {
    refresh_geom_locked(x, false);
    if (!isfinite(norm_x)) norm_x = 0.0;
    if (!isfinite(norm_y)) norm_y = 0.0;
    if (norm_x < 0.0) norm_x = 0.0;
    if (norm_x > 1.0) norm_x = 1.0;
    if (norm_y < 0.0) norm_y = 0.0;
    if (norm_y > 1.0) norm_y = 1.0;

    int w = x->disp.width > 0 ? x->disp.width : DisplayWidth(x->dpy, x->screen);
    int h = x->disp.height > 0 ? x->disp.height : DisplayHeight(x->dpy, x->screen);
    int px = x->disp.x + (int)lround(norm_x * (double)(w > 1 ? w - 1 : 0));
    int py = x->disp.y + (int)lround(norm_y * (double)(h > 1 ? h - 1 : 0));

    XTestFakeMotionEvent(x->dpy, x->screen, px, py, CurrentTime);
    XFlush(x->dpy);
}

void tr_input_x11_mouse_move(tr_input_x11_t *x, double norm_x, double norm_y) {
    if (!x) {
        return;
    }
    pthread_mutex_lock(&x->lock);
    move_locked(x, norm_x, norm_y);
    pthread_mutex_unlock(&x->lock);
}

void tr_input_x11_mouse_button(tr_input_x11_t *x, uint32_t button_index, bool down) {
    if (!x || button_index > 4u) {
        return;
    }
    unsigned btn = x11_button_for_dom(button_index);
    if (btn == 0u) {
        return;
    }
    pthread_mutex_lock(&x->lock);
    if (down) {
        x->held_buttons |= (1u << button_index);
    } else {
        x->held_buttons &= ~(1u << button_index);
    }
    XTestFakeButtonEvent(x->dpy, btn, down ? True : False, CurrentTime);
    XFlush(x->dpy);
    pthread_mutex_unlock(&x->lock);
}

static void click_button_locked(tr_input_x11_t *x, unsigned btn, int count) {
    if (btn == 0u || count <= 0) {
        return;
    }
    if (count > 12) {
        count = 12;
    }
    for (int i = 0; i < count; ++i) {
        XTestFakeButtonEvent(x->dpy, btn, True, CurrentTime);
        XTestFakeButtonEvent(x->dpy, btn, False, CurrentTime);
    }
}

void tr_input_x11_mouse_wheel(tr_input_x11_t *x, double dx, double dy) {
    if (!x) {
        return;
    }
    if (!isfinite(dx)) dx = 0.0;
    if (!isfinite(dy)) dy = 0.0;
    if (dx < -10000.0) dx = -10000.0;
    if (dx > 10000.0) dx = 10000.0;
    if (dy < -10000.0) dy = -10000.0;
    if (dy > 10000.0) dy = 10000.0;
    if (dx == 0.0 && dy == 0.0) {
        return;
    }

    pthread_mutex_lock(&x->lock);

    if (dy != 0.0) {
        x->wheel_acc_y += dy / 100.0;
        int steps = (int)x->wheel_acc_y;
        if (steps > 12) {
            steps = 12;
            x->wheel_acc_y = 0.0;
        } else if (steps < -12) {
            steps = -12;
            x->wheel_acc_y = 0.0;
        } else {
            x->wheel_acc_y -= (double)steps;
        }
        if (steps > 0) {
            click_button_locked(x, 5u, steps); /* scroll down */
        } else if (steps < 0) {
            click_button_locked(x, 4u, -steps); /* scroll up */
        }
    }

    if (dx != 0.0) {
        x->wheel_acc_x += dx / 100.0;
        int steps = (int)x->wheel_acc_x;
        if (steps > 12) {
            steps = 12;
            x->wheel_acc_x = 0.0;
        } else if (steps < -12) {
            steps = -12;
            x->wheel_acc_x = 0.0;
        } else {
            x->wheel_acc_x -= (double)steps;
        }
        if (steps > 0) {
            click_button_locked(x, 7u, steps); /* scroll right */
        } else if (steps < 0) {
            click_button_locked(x, 6u, -steps); /* scroll left */
        }
    }

    XFlush(x->dpy);
    pthread_mutex_unlock(&x->lock);
}

void tr_input_x11_magnify(tr_input_x11_t *x, tr_magnify_phase_t phase,
                          bool has_pos, double norm_x, double norm_y, double amount) {
    if (!x) {
        return;
    }
    pthread_mutex_lock(&x->lock);
    if (phase == TR_MAGNIFY_END) {
        if (x->magnify_ctrl) {
            XTestFakeKeyEvent(x->dpy, (KeyCode)(TR_X11_KEY_LEFTCTRL + TR_X11_KEYCODE_OFFSET),
                              False, CurrentTime);
            x->magnify_ctrl = false;
        }
        x->magnify_active = false;
        XFlush(x->dpy);
        pthread_mutex_unlock(&x->lock);
        return;
    }

    if (has_pos && isfinite(norm_x) && isfinite(norm_y)) {
        move_locked(x, norm_x, norm_y);
    }
    x->magnify_active = true;

    if (!x->magnify_ctrl && !key_bitset_get(x->pressed_keys, TR_X11_KEY_LEFTCTRL)) {
        XTestFakeKeyEvent(x->dpy, (KeyCode)(TR_X11_KEY_LEFTCTRL + TR_X11_KEYCODE_OFFSET),
                          True, CurrentTime);
        x->magnify_ctrl = true;
    }

    if (isfinite(amount) && amount != 0.0) {
        if (amount < -4.0) amount = -4.0;
        if (amount > 4.0) amount = 4.0;
        int clicks = (int)lround(amount * 2.0);
        if (clicks == 0) {
            clicks = amount > 0.0 ? 1 : -1;
        }
        if (clicks > 8) clicks = 8;
        if (clicks < -8) clicks = -8;
        if (clicks > 0) {
            click_button_locked(x, 4u, clicks); /* zoom in: wheel up */
        } else {
            click_button_locked(x, 5u, -clicks); /* zoom out: wheel down */
        }
    }

    XFlush(x->dpy);
    pthread_mutex_unlock(&x->lock);
}

static void ensure_scratch_locked(tr_input_x11_t *x) {
    if (x->scratch_keycode > 0) {
        return;
    }
    int min_kc = 8, max_kc = 255;
    XDisplayKeycodes(x->dpy, &min_kc, &max_kc);
    if (max_kc < min_kc || max_kc > 255) {
        max_kc = 255;
    }
    int per = 0;
    KeySym *map = XGetKeyboardMapping(x->dpy, (KeyCode)min_kc,
                                      max_kc - min_kc + 1, &per);
    if (!map || per <= 0 || per > (int)(sizeof(x->scratch_orig) / sizeof(x->scratch_orig[0]))) {
        if (map) XFree(map);
        return;
    }
    int found = -1;
    for (int kc = max_kc; kc >= min_kc; --kc) {
        KeySym *row = map + (size_t)(kc - min_kc) * (size_t)per;
        bool assigned = false;
        for (int c = 0; c < per; ++c) {
            if (row[c] != NoSymbol) {
                assigned = true;
                break;
            }
        }
        if (!assigned) {
            found = kc;
            break;
        }
    }
    if (found > 0) {
        x->scratch_keycode = found;
        x->scratch_per = per;
        memcpy(x->scratch_orig,
               map + (size_t)(found - min_kc) * (size_t)per,
               (size_t)per * sizeof(KeySym));
    }
    XFree(map);
}

static bool scratch_type_locked(tr_input_x11_t *x, KeySym ks) {
    ensure_scratch_locked(x);
    if (x->scratch_keycode <= 0) {
        return false;
    }
    KeySym row[16];
    for (size_t i = 0; i < sizeof(row) / sizeof(row[0]); ++i) {
        row[i] = NoSymbol;
    }
    row[0] = ks;
    XChangeKeyboardMapping(x->dpy, x->scratch_keycode, x->scratch_per, row, 1);
    XSync(x->dpy, False);
    XTestFakeKeyEvent(x->dpy, (KeyCode)x->scratch_keycode, True, CurrentTime);
    XTestFakeKeyEvent(x->dpy, (KeyCode)x->scratch_keycode, False, CurrentTime);
    XSync(x->dpy, False);
    XChangeKeyboardMapping(x->dpy, x->scratch_keycode, x->scratch_per,
                           x->scratch_orig, 1);
    XSync(x->dpy, False);
    return true;
}

static bool server_key_down(Display *dpy, KeyCode kc) {
    if (kc == 0) {
        return false;
    }
    char keys[32];
    XQueryKeymap(dpy, keys);
    return ((keys[(unsigned)kc / 8u] >> ((unsigned)kc % 8u)) & 1) != 0;
}

static void tap_with_mods_locked(tr_input_x11_t *x, KeyCode kc,
                                 bool need_shift, bool need_altgr) {
    if (kc == 0) {
        return;
    }
    KeyCode shift_kc = XKeysymToKeycode(x->dpy, XK_Shift_L);
    KeyCode altgr_kc = XKeysymToKeycode(x->dpy, XK_ISO_Level3_Shift);
    if (altgr_kc == 0) {
        altgr_kc = XKeysymToKeycode(x->dpy, XK_Mode_switch);
    }
    bool press_shift = need_shift && shift_kc != 0 && !server_key_down(x->dpy, shift_kc);
    bool press_alt = need_altgr && altgr_kc != 0 && !server_key_down(x->dpy, altgr_kc);

    if (press_shift) {
        XTestFakeKeyEvent(x->dpy, shift_kc, True, CurrentTime);
    }
    if (press_alt) {
        XTestFakeKeyEvent(x->dpy, altgr_kc, True, CurrentTime);
    }
    XTestFakeKeyEvent(x->dpy, kc, True, CurrentTime);
    XTestFakeKeyEvent(x->dpy, kc, False, CurrentTime);
    if (press_alt) {
        XTestFakeKeyEvent(x->dpy, altgr_kc, False, CurrentTime);
    }
    if (press_shift) {
        XTestFakeKeyEvent(x->dpy, shift_kc, False, CurrentTime);
    }
    XFlush(x->dpy);
}

static bool type_keysym_locked(tr_input_x11_t *x, uint32_t cp) {
    if (cp == 0) {
        return true;
    }
    KeySym ks;
    if (cp == '\n' || cp == '\r') {
        ks = XK_Return;
    } else if (cp == '\t') {
        ks = XK_Tab;
    } else if (cp == '\b') {
        ks = XK_BackSpace;
    } else if (cp <= 0xffu) {
        ks = (KeySym)cp;
    } else if (cp <= 0x10ffffu) {
        ks = (KeySym)(0x01000000u | cp);
    } else {
        return false;
    }

    KeyCode kc = XKeysymToKeycode(x->dpy, ks);
    if (kc != 0) {
        int group = 0;
        XkbStateRec st;
        if (XkbGetState(x->dpy, XkbUseCoreKbd, &st) == Success) {
            group = st.group;
        }
        for (int level = 0; level < 4; ++level) {
            KeySym got = XkbKeycodeToKeysym(x->dpy, kc, group, level);
            if (got == ks) {
                tap_with_mods_locked(x, kc, level == 1 || level == 3, level >= 2);
                return true;
            }
        }
    }
    return scratch_type_locked(x, ks);
}

static bool next_utf8(const char **pp, uint32_t *out) {
    const unsigned char *s = (const unsigned char *)*pp;
    if (!*s) {
        return false;
    }
    uint32_t cp = 0;
    size_t n = 0;
    if (s[0] < 0x80u) {
        cp = s[0];
        n = 1;
    } else if ((s[0] & 0xe0u) == 0xc0u &&
               (s[1] & 0xc0u) == 0x80u) {
        cp = ((uint32_t)(s[0] & 0x1fu) << 6) | (uint32_t)(s[1] & 0x3fu);
        n = 2;
    } else if ((s[0] & 0xf0u) == 0xe0u &&
               (s[1] & 0xc0u) == 0x80u && (s[2] & 0xc0u) == 0x80u) {
        cp = ((uint32_t)(s[0] & 0x0fu) << 12) |
             ((uint32_t)(s[1] & 0x3fu) << 6) |
             (uint32_t)(s[2] & 0x3fu);
        n = 3;
    } else if ((s[0] & 0xf8u) == 0xf0u &&
               (s[1] & 0xc0u) == 0x80u && (s[2] & 0xc0u) == 0x80u &&
               (s[3] & 0xc0u) == 0x80u) {
        cp = ((uint32_t)(s[0] & 0x07u) << 18) |
             ((uint32_t)(s[1] & 0x3fu) << 12) |
             ((uint32_t)(s[2] & 0x3fu) << 6) |
             (uint32_t)(s[3] & 0x3fu);
        n = 4;
    } else {
        *pp += 1;
        *out = 0;
        return false;
    }
    *pp += n;
    *out = cp;
    return true;
}

void tr_input_x11_key(tr_input_x11_t *x, const char *dom_code, bool down, uint8_t mods) {
    (void)mods;
    if (!x || !dom_code) {
        return;
    }
    uint32_t ev = tr_input_dom_code_to_evdev(dom_code);
    if (ev == 0u) {
        return;
    }
    uint32_t kc = ev + TR_X11_KEYCODE_OFFSET;
    if (kc < 8u || kc > 255u) {
        return;
    }
    pthread_mutex_lock(&x->lock);
    if (down && ev == TR_X11_KEY_LEFTCTRL && x->magnify_ctrl) {
        x->magnify_ctrl = false;
    }
    key_bitset_set(x->pressed_keys, ev, down);
    XTestFakeKeyEvent(x->dpy, (KeyCode)kc, down ? True : False, CurrentTime);
    XFlush(x->dpy);
    pthread_mutex_unlock(&x->lock);
}

void tr_input_x11_text(tr_input_x11_t *x, const char *utf8_text) {
    if (!x || !utf8_text || !utf8_text[0]) {
        return;
    }
    pthread_mutex_lock(&x->lock);
    const char *p = utf8_text;
    uint32_t emitted = 0;
    while (*p && emitted < 4096u) {
        uint32_t cp = 0;
        if (!next_utf8(&p, &cp)) {
            continue;
        }
        if (cp == '\r' && *p == '\n') {
            p++;
        }
        if (cp == 0) {
            continue;
        }
        (void)type_keysym_locked(x, cp);
        emitted++;
    }
    pthread_mutex_unlock(&x->lock);
}

void tr_input_x11_release_all(tr_input_x11_t *x) {
    if (!x) {
        return;
    }
    pthread_mutex_lock(&x->lock);
    release_all_locked(x);
    pthread_mutex_unlock(&x->lock);
}

void tr_input_x11_set_idle_inhibit(tr_input_x11_t *x, bool active) {
    (void)x;
    (void)active;
}

#else

typedef int tr_input_x11_unused_t;

#endif /* TAILREMOTE_HAS_X11 */
