#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "tr_capture_internal.h"
#include "x11/tr_x11.h"

#ifdef TAILREMOTE_HAS_X11

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XShm.h>
#include <X11/extensions/Xfixes.h>

#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    XImage          *img;
    XShmSegmentInfo  shminfo;
    bool             shm_attached;
    int              shmid;
    uint8_t         *shm_addr;
    bool             use_shm;
    uint8_t         *conv;
    size_t           conv_cap;
    uint8_t         *data;
    size_t           bytes;
    uint32_t         alloc_w;
    uint32_t         alloc_h;
    uint32_t         frame_w;
    uint32_t         frame_h;
    uint32_t         stride;
    bool             standard_layout;
} x11_slot_t;

typedef struct tr_capture_x11 tr_capture_x11_t;

struct tr_capture_x11 {
    tr_capture_t *cap;
    Display      *dpy;
    int           screen;
    Window        root;
    Visual       *visual;
    int           depth;
    bool          has_shm;
    bool          has_xfixes;
    tr_display_t  disp;

    x11_slot_t slots[TR_BUF_SLOTS];

    pthread_t       thread;
    pthread_t       worker;
    bool            worker_started;
    pthread_mutex_t mu;
    pthread_cond_t  cv;
    int             queued_idx;
    int             worker_idx;
    int64_t         queued_pts;
    bool            stop_worker;
};

static int64_t x11_mono_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000LL + (int64_t)ts.tv_nsec / 1000LL;
}

static int64_t x11_mono_ms(void) {
    return x11_mono_us() / 1000LL;
}

static void slot_destroy(tr_capture_x11_t *x11, x11_slot_t *s) {
    if (!s) {
        return;
    }
    if (s->shm_attached && x11 && x11->dpy) {
        XShmDetach(x11->dpy, &s->shminfo);
        XSync(x11->dpy, False);
        s->shm_attached = false;
    }
    if (s->img) {
        s->img->data = NULL;
        XDestroyImage(s->img);
        s->img = NULL;
    }
    if (s->shm_addr) {
        shmdt(s->shm_addr);
        s->shm_addr = NULL;
    }
    free(s->conv);
    s->conv = NULL;
    s->conv_cap = 0;
    s->data = NULL;
    s->bytes = 0;
    s->use_shm = false;
    s->shmid = -1;
    s->alloc_w = 0;
    s->alloc_h = 0;
    s->frame_w = 0;
    s->frame_h = 0;
    s->stride = 0;
    s->standard_layout = false;
}

static atomic_int g_x11_shm_xerror = ATOMIC_VAR_INIT(0);

static int x11_shm_error_handler(Display *dpy, XErrorEvent *ev) {
    (void)dpy;
    atomic_store(&g_x11_shm_xerror, (int)ev->error_code);
    return 0;
}

static bool slot_ensure_conv(x11_slot_t *s, size_t need) {
    if (s->conv_cap >= need) {
        return true;
    }
    uint8_t *p = (uint8_t *)realloc(s->conv, need);
    if (!p) {
        return false;
    }
    s->conv = p;
    s->conv_cap = need;
    return true;
}

static bool img_is_standard_bgrx(const XImage *img) {
    return img && img->bits_per_pixel == 32 &&
           img->byte_order == LSBFirst &&
           img->red_mask == 0xff0000UL &&
           img->green_mask == 0x00ff00UL &&
           img->blue_mask == 0x000000ffUL;
}

static bool slot_alloc(tr_capture_x11_t *x11, x11_slot_t *s, uint32_t w, uint32_t h) {
    slot_destroy(x11, s);
    s->shmid = -1;
    if (!x11 || !x11->dpy || w == 0 || h == 0) {
        return false;
    }

    bool ok = false;
    if (x11->has_shm) {
        s->img = XShmCreateImage(x11->dpy, x11->visual, x11->depth, ZPixmap, NULL,
                                 &s->shminfo, w, h);
        if (s->img && s->img->bytes_per_line > 0 && s->img->height == (int)h) {
            size_t size = (size_t)s->img->bytes_per_line * (size_t)h;
            s->shmid = shmget(IPC_PRIVATE, size, IPC_CREAT | 0600);
            if (s->shmid >= 0) {
                void *addr = shmat(s->shmid, NULL, 0);
                if (addr != (void *)-1) {
                    s->img->data = (char *)addr;
                    s->shminfo.shmid = s->shmid;
                    s->shminfo.shmaddr = (char *)addr;
                    s->shminfo.readOnly = False;
                    XErrorHandler old_handler = XSetErrorHandler(x11_shm_error_handler);
                    atomic_store(&g_x11_shm_xerror, 0);
                    Bool attached = XShmAttach(x11->dpy, &s->shminfo);
                    XSync(x11->dpy, False);
                    int shm_err = atomic_load(&g_x11_shm_xerror);
                    XSetErrorHandler(old_handler);
                    if (attached && shm_err == 0) {
                        (void)shmctl(s->shmid, IPC_RMID, NULL);
                        s->shm_addr = (uint8_t *)addr;
                        s->shm_attached = true;
                        s->use_shm = true;
                        s->standard_layout = img_is_standard_bgrx(s->img);
                        s->stride = (uint32_t)s->img->bytes_per_line;
                        if (s->standard_layout ||
                            slot_ensure_conv(s, (size_t)w * (size_t)h * 4u)) {
                            ok = true;
                        }
                    } else {
                        (void)shmctl(s->shmid, IPC_RMID, NULL);
                        shmdt(addr);
                        s->img->data = NULL;
                        x11->has_shm = false;
                    }
                } else {
                    (void)shmctl(s->shmid, IPC_RMID, NULL);
                    s->img->data = NULL;
                }
            }
        }
        if (!ok) {
            slot_destroy(x11, s);
            s->shmid = -1;
        }
    }

    if (!ok) {
        if (!slot_ensure_conv(s, (size_t)w * (size_t)h * 4u)) {
            return false;
        }
        s->use_shm = false;
        s->standard_layout = true;
        s->stride = w * 4u;
        s->data = s->conv;
        ok = true;
    }

    s->alloc_w = w;
    s->alloc_h = h;
    s->frame_w = w;
    s->frame_h = h;
    return ok;
}

static inline uint8_t mask_to_u8(unsigned long px, unsigned long mask) {
    if (!mask) {
        return 0;
    }
    unsigned shift = 0;
    unsigned long m = mask;
    while (m && !(m & 1UL)) {
        m >>= 1;
        shift++;
    }
    if (!m) {
        return 0;
    }
    unsigned long v = (px & mask) >> shift;
    return (uint8_t)((v * 255UL) / m);
}

static void image_to_bgrx(const XImage *img, uint8_t *dst, uint32_t w, uint32_t h,
                          bool standard) {
    if (standard) {
        size_t row_bytes = (size_t)w * 4u;
        for (uint32_t y = 0; y < h; ++y) {
            const uint8_t *src = (const uint8_t *)img->data + (size_t)y * (size_t)img->bytes_per_line;
            memcpy(dst + (size_t)y * row_bytes, src, row_bytes);
        }
        return;
    }
    for (uint32_t y = 0; y < h; ++y) {
        uint8_t *row = dst + (size_t)y * (size_t)w * 4u;
        for (uint32_t x = 0; x < w; ++x) {
            unsigned long px = XGetPixel((XImage *)img, (int)x, (int)y);
            row[(size_t)x * 4u + 0u] = mask_to_u8(px, img->blue_mask);
            row[(size_t)x * 4u + 1u] = mask_to_u8(px, img->green_mask);
            row[(size_t)x * 4u + 2u] = mask_to_u8(px, img->red_mask);
            row[(size_t)x * 4u + 3u] = 0xffu;
        }
    }
}

static void composite_cursor(tr_capture_x11_t *x11, x11_slot_t *s,
                             int disp_x, int disp_y, int frame_w, int frame_h) {
    XFixesCursorImage *cur = XFixesGetCursorImage(x11->dpy);
    if (!cur) {
        return;
    }
    if (!cur->pixels || cur->width == 0 || cur->height == 0 || cur->width > 512 || cur->height > 512) {
        XFree(cur);
        return;
    }
    int cx = (int)cur->x - (int)cur->xhot - disp_x;
    int cy = (int)cur->y - (int)cur->yhot - disp_y;
    uint8_t *dst = s->data;
    uint32_t stride = s->stride;

    for (uint32_t y = 0; y < cur->height; ++y) {
        int dy = cy + (int)y;
        if (dy < 0 || dy >= frame_h) {
            continue;
        }
        uint8_t *row = dst + (size_t)dy * (size_t)stride;
        for (uint32_t x = 0; x < cur->width; ++x) {
            int dx = cx + (int)x;
            if (dx < 0 || dx >= frame_w) {
                continue;
            }
            uint32_t p = (uint32_t)cur->pixels[(size_t)y * (size_t)cur->width + (size_t)x];
            uint32_t a = (p >> 24) & 0xffu;
            if (a == 0) {
                continue;
            }
            uint32_t sr = (p >> 16) & 0xffu;
            uint32_t sg = (p >> 8) & 0xffu;
            uint32_t sb = p & 0xffu;
            uint32_t ia = 255u - a;
            uint8_t *d = row + (size_t)dx * 4u;
            d[0] = (uint8_t)(sb + (uint32_t)d[0] * ia / 255u);
            d[1] = (uint8_t)(sg + (uint32_t)d[1] * ia / 255u);
            d[2] = (uint8_t)(sr + (uint32_t)d[2] * ia / 255u);
            d[3] = 0xffu;
        }
    }
    XFree(cur);
}

static bool capture_frame(tr_capture_x11_t *x11, x11_slot_t *s,
                          const tr_display_t *disp, bool show_cursor) {
    int sw = DisplayWidth(x11->dpy, x11->screen);
    int sh = DisplayHeight(x11->dpy, x11->screen);
    int x = disp->x;
    int y = disp->y;
    int w = disp->width;
    int h = disp->height;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (w <= 0 || h <= 0 || x >= sw || y >= sh) {
        return false;
    }
    if (x + w > sw) w = sw - x;
    if (y + h > sh) h = sh - y;
    if (w <= 0 || h <= 0) {
        return false;
    }

    if ((uint32_t)w != s->alloc_w || (uint32_t)h != s->alloc_h) {
        if (!slot_alloc(x11, s, (uint32_t)w, (uint32_t)h)) {
            return false;
        }
    }

    bool got = false;
    if (s->use_shm && s->img) {
        if (XShmGetImage(x11->dpy, x11->root, s->img, x, y, AllPlanes)) {
            if (s->standard_layout) {
                s->data = (uint8_t *)s->img->data;
                s->stride = (uint32_t)s->img->bytes_per_line;
                got = true;
            } else if (s->conv && s->conv_cap >= (size_t)w * (size_t)h * 4u) {
                image_to_bgrx(s->img, s->conv, (uint32_t)w, (uint32_t)h, false);
                s->data = s->conv;
                s->stride = (uint32_t)w * 4u;
                got = true;
            }
        }
        if (!got) {
            s->use_shm = false;
        }
    }

    if (!got) {
        XImage *img = XGetImage(x11->dpy, x11->root, x, y, (unsigned int)w, (unsigned int)h,
                                AllPlanes, ZPixmap);
        if (!img) {
            return false;
        }
        if (!slot_ensure_conv(s, (size_t)w * (size_t)h * 4u)) {
            XDestroyImage(img);
            return false;
        }
        image_to_bgrx(img, s->conv, (uint32_t)w, (uint32_t)h, img_is_standard_bgrx(img));
        XDestroyImage(img);
        s->data = s->conv;
        s->stride = (uint32_t)w * 4u;
        got = true;
    }

    s->bytes = (size_t)s->stride * (size_t)h;
    s->frame_w = (uint32_t)w;
    s->frame_h = (uint32_t)h;

    if (show_cursor && x11->has_xfixes) {
        composite_cursor(x11, s, x, y, w, h);
    }
    return true;
}

static void *x11_worker_main(void *arg) {
    tr_capture_x11_t *x11 = (tr_capture_x11_t *)arg;
    tr_capture_t *cap = x11->cap;

    pthread_mutex_lock(&x11->mu);
    for (;;) {
        while (!x11->stop_worker && x11->queued_idx < 0) {
            pthread_cond_wait(&x11->cv, &x11->mu);
        }
        if (x11->queued_idx < 0 && x11->stop_worker) {
            break;
        }
        int idx = x11->queued_idx;
        x11->queued_idx = -1;
        x11->worker_idx = idx;
        int64_t pts = x11->queued_pts;
        pthread_mutex_unlock(&x11->mu);

        x11_slot_t *s = &x11->slots[idx];
        tr_frame_t f;
        memset(&f, 0, sizeof(f));
        f.width = s->frame_w;
        f.height = s->frame_h;
        f.stride = s->stride;
        f.drm_format = TR_DRM_FORMAT_XRGB8888;
        f.dmabuf_fd = -1;
        f.source_cap = cap;
        f.shm_data = s->data;
        f.shm_size = s->bytes;
        f.pts_us = pts;
        f.is_dmabuf = false;
        f.is_settle = false;
        f.y_invert = false;
        if (cap->on_frame) {
            cap->on_frame(&f, cap->userdata);
        }

        pthread_mutex_lock(&x11->mu);
        x11->worker_idx = -1;
        pthread_cond_broadcast(&x11->cv);
    }
    pthread_mutex_unlock(&x11->mu);
    return NULL;
}

static void x11_capture_cleanup(tr_capture_x11_t *x11) {
    tr_capture_t *cap = x11->cap;
    pthread_mutex_lock(&x11->mu);
    x11->stop_worker = true;
    pthread_cond_signal(&x11->cv);
    pthread_mutex_unlock(&x11->mu);
    if (x11->worker_started) {
        pthread_join(x11->worker, NULL);
        x11->worker_started = false;
    }
    for (int i = 0; i < TR_BUF_SLOTS; ++i) {
        slot_destroy(x11, &x11->slots[i]);
    }
    if (x11->dpy) {
        XCloseDisplay(x11->dpy);
        x11->dpy = NULL;
    }
    atomic_store(&cap->active, false);
    tr_capture_release_cursor_hide(cap);
}

static void *x11_capture_thread_main(void *arg) {
    tr_capture_x11_t *x11 = (tr_capture_x11_t *)arg;
    tr_capture_t *cap = x11->cap;

    x11->dpy = tr_x11_open();
    if (!x11->dpy) {
        fprintf(stderr, "[capture] failed to open X11 display\n");
        atomic_store(&cap->active, false);
        tr_capture_release_cursor_hide(cap);
        return NULL;
    }
    x11->screen = DefaultScreen(x11->dpy);
    x11->root = RootWindow(x11->dpy, x11->screen);
    x11->visual = DefaultVisual(x11->dpy, x11->screen);
    x11->depth = DefaultDepth(x11->dpy, x11->screen);
    x11->has_shm = XShmQueryExtension(x11->dpy) ? true : false;
    const char *no_shm = getenv("TAILREMOTE_X11_DISABLE_SHM");
    if (no_shm && no_shm[0] == '1') {
        x11->has_shm = false;
    }
    int ev_base = 0, err_base = 0;
    x11->has_xfixes = XFixesQueryExtension(x11->dpy, &ev_base, &err_base) ? true : false;

    if (!tr_x11_resolve_display(x11->dpy, cap->display_id, &x11->disp)) {
        memset(&x11->disp, 0, sizeof(x11->disp));
        x11->disp.width = DisplayWidth(x11->dpy, x11->screen);
        x11->disp.height = DisplayHeight(x11->dpy, x11->screen);
        x11->disp.refresh_hz = 60;
        x11->disp.scale = 1.0f;
    }
    if (x11->disp.width <= 0 || x11->disp.height <= 0) {
        x11_capture_cleanup(x11);
        return NULL;
    }

    for (int i = 0; i < TR_BUF_SLOTS; ++i) {
        if (!slot_alloc(x11, &x11->slots[i], (uint32_t)x11->disp.width,
                        (uint32_t)x11->disp.height)) {
            x11_capture_cleanup(x11);
            return NULL;
        }
    }

    if (pthread_create(&x11->worker, NULL, x11_worker_main, x11) != 0) {
        x11_capture_cleanup(x11);
        return NULL;
    }
    x11->worker_started = true;

    int64_t next_capture_us = 0;
    int64_t last_geom_ms = x11_mono_ms();

    while (!atomic_load(&cap->stop_req)) {
        int fps = atomic_load(&cap->target_fps);
        if (fps <= 0) fps = 60;
        if (fps > 240) fps = 240;
        int64_t interval_us = 1000000LL / (int64_t)fps;

        if (atomic_exchange(&cap->settle_req, false)) {
            next_capture_us = 0;
        }
        if (atomic_exchange(&cap->cursor_dirty, false)) {
            next_capture_us = 0;
        }

        int64_t now = x11_mono_us();
        if (now >= next_capture_us) {
            pthread_mutex_lock(&x11->mu);
            int queued = x11->queued_idx;
            int working = x11->worker_idx;
            pthread_mutex_unlock(&x11->mu);

            int slot = -1;
            for (int i = 0; i < TR_BUF_SLOTS; ++i) {
                if (i != queued && i != working) {
                    slot = i;
                    break;
                }
            }

            if (slot >= 0) {
                bool show = atomic_load(&cap->show_cursor);
                bool ok = capture_frame(x11, &x11->slots[slot], &x11->disp, show);
                if (ok) {
                    pthread_mutex_lock(&x11->mu);
                    x11->queued_idx = slot;
                    x11->queued_pts = x11_mono_us();
                    pthread_cond_signal(&x11->cv);
                    pthread_mutex_unlock(&x11->mu);
                    next_capture_us = now + interval_us;
                } else {
                    next_capture_us = now + 20000LL;
                }
            } else {
                next_capture_us = now + 2000LL;
            }
        }

        if (x11_mono_ms() - last_geom_ms >= 1000) {
            last_geom_ms = x11_mono_ms();
            tr_display_t nd;
            if (tr_x11_resolve_display(x11->dpy, cap->display_id, &nd) &&
                nd.width > 0 && nd.height > 0) {
                bool size_changed = (nd.width != x11->disp.width || nd.height != x11->disp.height);
                bool moved = (nd.x != x11->disp.x || nd.y != x11->disp.y);
                if (!size_changed) {
                    if (moved) {
                        x11->disp = nd;
                        next_capture_us = 0;
                    }
                } else {
                    pthread_mutex_lock(&x11->mu);
                    x11->queued_idx = -1;
                    while (x11->worker_idx >= 0 && !atomic_load(&cap->stop_req)) {
                        pthread_cond_wait(&x11->cv, &x11->mu);
                    }
                    bool stopping = atomic_load(&cap->stop_req);
                    pthread_mutex_unlock(&x11->mu);
                    if (stopping) {
                        break;
                    }
                    x11->disp = nd;
                    bool alloc_ok = true;
                    for (int i = 0; i < TR_BUF_SLOTS; ++i) {
                        if (!slot_alloc(x11, &x11->slots[i], (uint32_t)nd.width,
                                        (uint32_t)nd.height)) {
                            alloc_ok = false;
                            break;
                        }
                    }
                    if (!alloc_ok) {
                        break;
                    }
                    next_capture_us = 0;
                }
            }
        }

        now = x11_mono_us();
        int timeout_ms = 250;
        if (next_capture_us <= now) {
            timeout_ms = 0;
        } else {
            int64_t delta = (next_capture_us - now + 999LL) / 1000LL;
            if (delta > 250) delta = 250;
            timeout_ms = (int)delta;
        }

        struct pollfd pfd;
        pfd.fd = cap->wake_fd;
        pfd.events = POLLIN;
        pfd.revents = 0;
        int pr = poll(&pfd, 1, timeout_ms);
        if (pr > 0 && (pfd.revents & POLLIN)) {
            uint64_t v = 0;
            ssize_t ign = read(cap->wake_fd, &v, sizeof(v));
            (void)ign;
        } else if (pr < 0 && errno != EINTR) {
            break;
        }
    }

    x11_capture_cleanup(x11);
    return NULL;
}

int tr_capture_x11_start(tr_capture_t *cap) {
    if (!cap) {
        return -1;
    }
    tr_capture_x11_t *x11 = (tr_capture_x11_t *)calloc(1, sizeof(*x11));
    if (!x11) {
        return -1;
    }
    x11->cap = cap;
    x11->queued_idx = -1;
    x11->worker_idx = -1;
    pthread_mutex_init(&x11->mu, NULL);
    pthread_cond_init(&x11->cv, NULL);
    cap->x11 = x11;

    if (pthread_create(&x11->thread, NULL, x11_capture_thread_main, x11) != 0) {
        cap->x11 = NULL;
        pthread_cond_destroy(&x11->cv);
        pthread_mutex_destroy(&x11->mu);
        free(x11);
        return -1;
    }
    return 0;
}

void tr_capture_x11_stop(tr_capture_t *cap) {
    if (!cap || !cap->x11) {
        return;
    }
    tr_capture_x11_t *x11 = cap->x11;
    atomic_store(&cap->stop_req, true);
    if (cap->wake_fd >= 0) {
        uint64_t one = 1;
        ssize_t ign = write(cap->wake_fd, &one, sizeof(one));
        (void)ign;
    }
    pthread_join(x11->thread, NULL);
    pthread_cond_destroy(&x11->cv);
    pthread_mutex_destroy(&x11->mu);
    free(x11);
    cap->x11 = NULL;
}

#else

typedef int tr_capture_x11_unused_t;

#endif /* TAILREMOTE_HAS_X11 */
