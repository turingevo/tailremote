#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "tr_x11.h"

#ifdef TAILREMOTE_HAS_X11

#include <X11/Xlib.h>
#include <X11/extensions/Xrandr.h>

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static pthread_once_t g_x11_init_once = PTHREAD_ONCE_INIT;

static int x11_ignore_error(Display *dpy, XErrorEvent *ev) {
    (void)dpy;
    (void)ev;
    return 0;
}

static void x11_init_once(void) {
    XInitThreads();
    XSetErrorHandler(x11_ignore_error);
}

bool tr_x11_init(void) {
    pthread_once(&g_x11_init_once, x11_init_once);
    return true;
}

bool tr_x11_available(void) {
    const char *wl = getenv("WAYLAND_DISPLAY");
    if (wl && wl[0] != '\0') {
        return false;
    }
    const char *sess = getenv("XDG_SESSION_TYPE");
    if (sess && strcmp(sess, "wayland") == 0) {
        return false;
    }
    const char *disp = getenv("DISPLAY");
    if (!disp || disp[0] == '\0') {
        return false;
    }
    tr_x11_init();
    Display *dpy = XOpenDisplay(NULL);
    if (!dpy) {
        return false;
    }
    XCloseDisplay(dpy);
    return true;
}

Display *tr_x11_open(void) {
    tr_x11_init();
    return XOpenDisplay(NULL);
}

static int list_displays_randr(Display *dpy, Window root, tr_display_t *out, int max_out) {
    int event_base = 0, error_base = 0;
    if (!XRRQueryExtension(dpy, &event_base, &error_base)) {
        return -1;
    }
    XRRScreenResources *res = XRRGetScreenResourcesCurrent(dpy, root);
    if (!res) {
        return -1;
    }

    RROutput primary = XRRGetOutputPrimary(dpy, root);
    RRCrtc seen[32];
    int seen_count = 0;
    int count = 0;
    bool any_primary = false;

    for (int i = 0; i < res->noutput && count < max_out; ++i) {
        XRROutputInfo *oi = XRRGetOutputInfo(dpy, res, res->outputs[i]);
        if (!oi) {
            continue;
        }
        if (oi->connection != RR_Connected || oi->crtc == None) {
            XRRFreeOutputInfo(oi);
            continue;
        }
        bool duplicate = false;
        for (int j = 0; j < seen_count; ++j) {
            if (seen[j] == oi->crtc) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) {
            XRRFreeOutputInfo(oi);
            continue;
        }
        XRRCrtcInfo *ci = XRRGetCrtcInfo(dpy, res, oi->crtc);
        if (!ci || ci->width == 0 || ci->height == 0) {
            if (ci) XRRFreeCrtcInfo(ci);
            XRRFreeOutputInfo(oi);
            continue;
        }

        tr_display_t d;
        memset(&d, 0, sizeof(d));
        if (oi->name && oi->name[0]) {
            snprintf(d.id, sizeof(d.id), "%s", oi->name);
            snprintf(d.name, sizeof(d.name), "%s", oi->name);
        } else {
            snprintf(d.id, sizeof(d.id), "X11-%d", count);
            snprintf(d.name, sizeof(d.name), "X11 Display %d", count);
        }
        d.x = (int32_t)ci->x;
        d.y = (int32_t)ci->y;
        d.width = (int32_t)ci->width;
        d.height = (int32_t)ci->height;
        d.scale = 1.0f;
        d.refresh_hz = 60;
        d.primary = (res->outputs[i] == primary);
        d.headless = false;

        for (int m = 0; m < res->nmode; ++m) {
            if (res->modes[m].id == ci->mode) {
                double total = (double)res->modes[m].hTotal * (double)res->modes[m].vTotal;
                if (total > 0.0) {
                    int hz = (int)(((double)res->modes[m].dotClock / total) + 0.5);
                    if (hz > 0 && hz <= 1000) {
                        d.refresh_hz = hz;
                    }
                }
                break;
            }
        }

        if (seen_count < (int)(sizeof(seen) / sizeof(seen[0]))) {
            seen[seen_count++] = oi->crtc;
        }
        if (d.primary) {
            any_primary = true;
        }
        out[count++] = d;

        XRRFreeCrtcInfo(ci);
        XRRFreeOutputInfo(oi);
    }

    XRRFreeScreenResources(res);

    if (count > 0 && !any_primary) {
        out[0].primary = true;
    }
    return count;
}

static int list_displays_fallback(Display *dpy, tr_display_t *out, int max_out) {
    if (max_out <= 0) {
        return -1;
    }
    int screen = DefaultScreen(dpy);
    int w = DisplayWidth(dpy, screen);
    int h = DisplayHeight(dpy, screen);
    if (w <= 0 || h <= 0) {
        return -1;
    }
    tr_display_t d;
    memset(&d, 0, sizeof(d));
    snprintf(d.id, sizeof(d.id), "X11-0");
    snprintf(d.name, sizeof(d.name), "X11 Display");
    d.x = 0;
    d.y = 0;
    d.width = (int32_t)w;
    d.height = (int32_t)h;
    d.refresh_hz = 60;
    d.scale = 1.0f;
    d.primary = true;
    d.headless = false;
    out[0] = d;
    return 1;
}

int tr_x11_list_displays(Display *dpy_in, tr_display_t *out, int max_out) {
    if (!out || max_out <= 0) {
        return -1;
    }
    bool own = false;
    Display *dpy = dpy_in;
    if (!dpy) {
        dpy = tr_x11_open();
        if (!dpy) {
            return -1;
        }
        own = true;
    }

    int n = list_displays_randr(dpy, DefaultRootWindow(dpy), out, max_out);
    if (n <= 0) {
        n = list_displays_fallback(dpy, out, max_out);
    }

    if (own) {
        XCloseDisplay(dpy);
    }
    return n;
}

bool tr_x11_resolve_display(Display *dpy, const char *id, tr_display_t *out) {
    if (!dpy || !out) {
        return false;
    }
    tr_display_t list[16];
    int n = tr_x11_list_displays(dpy, list, 16);
    if (n <= 0) {
        return false;
    }
    if (id && id[0]) {
        for (int i = 0; i < n; ++i) {
            if (strcmp(list[i].id, id) == 0 || strcmp(list[i].name, id) == 0) {
                *out = list[i];
                return true;
            }
        }
    }
    for (int i = 0; i < n; ++i) {
        if (list[i].primary) {
            *out = list[i];
            return true;
        }
    }
    *out = list[0];
    return true;
}

#endif /* TAILREMOTE_HAS_X11 */
