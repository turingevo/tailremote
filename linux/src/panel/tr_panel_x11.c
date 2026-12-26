#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "tr_panel_internal.h"
#include "x11/tr_x11.h"

#ifdef TAILREMOTE_HAS_X11

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/cursorfont.h>
#include <X11/keysym.h>

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/eventfd.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t g_panel_x11_stop = 0;

static void on_panel_x11_signal(int sig) {
    (void)sig;
    g_panel_x11_stop = 1;
}

static int panel_x11_xerror(Display *dpy, XErrorEvent *ev) {
    (void)dpy;
    (void)ev;
    return 0;
}

typedef struct {
    Display *dpy;
    int      screen;
    Window   win;
    GC       gc;
    XImage  *img;
    uint8_t *pixels;
    int      buf_w;
    int      buf_h;
    int      win_w;
    int      win_h;
    Atom     wm_delete;
    Cursor   cur_default;
    Cursor   cur_hand;
    bool     has_hand;
} panel_x11_t;

static bool hit_equal_panel(tr_hit_t a, tr_hit_t b) {
    return a.kind == b.kind && a.peer_index == b.peer_index;
}

static bool hit_is_interactive_panel(tr_hit_t h) {
    return h.kind != TR_HIT_NONE && h.kind != TR_HIT_HEADER_DRAG &&
           h.kind != TR_HIT_UPDATE_SHEET_CARD && h.kind != TR_HIT_UPDATE_SHEET_BACKDROP;
}

static void panel_x11_set_pointer(panel_x11_t *x, tr_wl_panel_t *p, int px, int py) {
    p->ptr_x = (double)px - (double)p->state.shadow_pad;
    p->ptr_y = (double)py - (double)p->state.shadow_pad;
    p->ptr_inside = true;
    tr_hit_t nh = tr_panel_hit_test(&p->layout, &p->state, p->scroll_y, p->ptr_x, p->ptr_y);
    if (!hit_equal_panel(nh, p->hovered)) {
        p->hovered = nh;
        p->dirty = true;
    }
    if (x->has_hand) {
        Cursor cur = hit_is_interactive_panel(p->hovered) ? x->cur_hand : x->cur_default;
        XDefineCursor(x->dpy, x->win, cur);
    }
}

static void panel_x11_scroll(tr_wl_panel_t *p, int button) {
    double delta = (button == Button4) ? -60.0 : 60.0;
    double max_sc = tr_panel_max_content_scroll(&p->layout);
    double ns = p->scroll_y + delta;
    if (ns < 0.0) ns = 0.0;
    if (ns > max_sc) ns = max_sc;
    if (ns != p->scroll_y) {
        p->scroll_y = ns;
        p->hovered = tr_panel_hit_test(&p->layout, &p->state, p->scroll_y, p->ptr_x, p->ptr_y);
        p->dirty = true;
    }
}

static void panel_x11_process_events(panel_x11_t *x, tr_wl_panel_t *p) {
    while (XPending(x->dpy) > 0 && p->running) {
        XEvent ev;
        XNextEvent(x->dpy, &ev);
        switch (ev.type) {
        case Expose:
            if (ev.xexpose.count == 0) {
                p->dirty = true;
            }
            break;
        case ConfigureNotify:
            if (ev.xconfigure.width != x->win_w || ev.xconfigure.height != x->win_h) {
                x->win_w = ev.xconfigure.width;
                x->win_h = ev.xconfigure.height;
                p->dirty = true;
            }
            break;
        case MotionNotify:
            panel_x11_set_pointer(x, p, ev.xmotion.x, ev.xmotion.y);
            break;
        case LeaveNotify:
            p->ptr_inside = false;
            p->hovered = (tr_hit_t){ TR_HIT_NONE, -1 };
            p->pressed = (tr_hit_t){ TR_HIT_NONE, -1 };
            p->dirty = true;
            break;
        case ButtonPress:
            if (ev.xbutton.button == Button1) {
                panel_x11_set_pointer(x, p, ev.xbutton.x, ev.xbutton.y);
                tr_hit_t h = tr_panel_hit_test(&p->layout, &p->state, p->scroll_y,
                                               p->ptr_x, p->ptr_y);
                if (h.kind != TR_HIT_HEADER_DRAG) {
                    p->pressed = h;
                    p->dirty = true;
                }
            } else if (ev.xbutton.button == Button4 || ev.xbutton.button == Button5) {
                panel_x11_scroll(p, ev.xbutton.button);
            }
            break;
        case ButtonRelease:
            if (ev.xbutton.button == Button1) {
                panel_x11_set_pointer(x, p, ev.xbutton.x, ev.xbutton.y);
                tr_hit_t h = tr_panel_hit_test(&p->layout, &p->state, p->scroll_y,
                                               p->ptr_x, p->ptr_y);
                tr_hit_t was = p->pressed;
                p->pressed = (tr_hit_t){ TR_HIT_NONE, -1 };
                if (hit_equal_panel(h, was) && h.kind != TR_HIT_NONE) {
                    tr_panel_handle_click(p, h);
                }
                p->dirty = true;
            }
            break;
        case KeyPress: {
            p->kbd_mods = (uint32_t)ev.xkey.state;
            int keycode = (int)ev.xkey.keycode;
            if (keycode > 8) {
                tr_panel_inject_keyboard_key(p, (uint32_t)(keycode - 8));
            }
            break;
        }
        case DestroyNotify:
            if (ev.xdestroywindow.window == x->win) {
                x->win = 0;
                p->running = false;
            }
            break;
        case ClientMessage:
            if ((Atom)ev.xclient.data.l[0] == x->wm_delete) {
                p->running = false;
            }
            break;
        default:
            break;
        }
    }
}

static bool panel_x11_ensure_image(panel_x11_t *x, int w, int h) {
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (x->img && x->buf_w == w && x->buf_h == h) {
        return true;
    }
    if (x->img) {
        x->img->data = NULL;
        XDestroyImage(x->img);
        x->img = NULL;
    }
    free(x->pixels);
    x->pixels = NULL;
    size_t bytes = (size_t)w * (size_t)h * 4u;
    x->pixels = (uint8_t *)calloc(1, bytes);
    if (!x->pixels) {
        return false;
    }
    int depth = DefaultDepth(x->dpy, x->screen);
    Visual *vis = DefaultVisual(x->dpy, x->screen);
    x->img = XCreateImage(x->dpy, vis, (unsigned)depth, ZPixmap, 0,
                          (char *)x->pixels, (unsigned)w, (unsigned)h, 32, w * 4);
    if (!x->img) {
        free(x->pixels);
        x->pixels = NULL;
        return false;
    }
    x->buf_w = w;
    x->buf_h = h;
    return true;
}

static bool panel_x11_draw(panel_x11_t *x, tr_wl_panel_t *p) {
    int w = p->width;
    int h = p->height;
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (!panel_x11_ensure_image(x, w, h)) {
        return false;
    }

    cairo_surface_t *surf = p->gfx.image_surface_create_for_data(
        x->pixels, TR_CAIRO_FORMAT_ARGB32, w, h, w * 4);
    if (!surf) {
        return false;
    }
    cairo_t *cr = p->gfx.create(surf);
    if (!cr) {
        p->gfx.surface_destroy(surf);
        return false;
    }
    int64_t now_epoch = (int64_t)time(NULL);
    tr_panel_render(&p->gfx, cr, 1.0, 1.0, &p->layout, &p->pal, &p->state,
                    p->scroll_y, p->hovered, p->pressed, (tr_hit_t){ TR_HIT_NONE, -1 },
                    tr_panel_monotonic_ms(), now_epoch);
    p->gfx.surface_flush(surf);
    p->gfx.destroy(cr);
    p->gfx.surface_destroy(surf);

    if (x->win_w != w || x->win_h != h) {
        XWindowChanges wc;
        memset(&wc, 0, sizeof(wc));
        wc.width = w;
        wc.height = h;
        XConfigureWindow(x->dpy, x->win, CWWidth | CWHeight, &wc);
        XSizeHints *hints = XAllocSizeHints();
        if (hints) {
            hints->flags = PMinSize | PMaxSize;
            hints->min_width = hints->max_width = w;
            hints->min_height = hints->max_height = h;
            XSetWMNormalHints(x->dpy, x->win, hints);
            XFree(hints);
        }
        x->win_w = w;
        x->win_h = h;
    }

    XPutImage(x->dpy, x->win, x->gc, x->img, 0, 0, 0, 0, (unsigned)w, (unsigned)h);
    XFlush(x->dpy);
    p->dirty = false;
    return true;
}

static bool panel_x11_tick(tr_wl_panel_t *p, int *out_timeout_ms) {
    int64_t now = tr_panel_monotonic_ms();
    bool any_active_timer = false;

    if (p->state.copied_until_ms > 0) {
        if (now >= p->state.copied_until_ms) {
            p->state.copied_until_ms = 0;
            p->dirty = true;
        } else {
            any_active_timer = true;
        }
    }
    if (p->state.direct_copied_until_ms > 0) {
        if (now >= p->state.direct_copied_until_ms) {
            p->state.direct_copied_until_ms = 0;
            p->dirty = true;
        } else {
            any_active_timer = true;
        }
    }
    if (p->state.toast_until_ms > 0) {
        if (now >= p->state.toast_until_ms) {
            p->state.toast_until_ms = 0;
            p->state.toast_text[0] = '\0';
            p->dirty = true;
        } else {
            any_active_timer = true;
        }
    }
    for (size_t i = 0; i < p->state.peer_count; ++i) {
        tr_panel_peer_t *peer = &p->state.peers[i];
        if (peer->connecting_until_ms > 0) {
            if (now >= peer->connecting_until_ms) {
                peer->connecting_until_ms = 0;
                p->dirty = true;
            } else {
                any_active_timer = true;
            }
        }
        if (peer->waking_until_ms > 0) {
            if (now >= peer->waking_until_ms) {
                peer->waking_until_ms = 0;
                snprintf(peer->wake_feedback, sizeof(peer->wake_feedback), "%s",
                         peer->pending_wake_feedback[0] ? peer->pending_wake_feedback
                                                        : "Wake signal sent");
                peer->wake_feedback_is_err = peer->pending_wake_is_err;
                peer->wake_feedback_until_ms = now + 4000;
                p->dirty = true;
                any_active_timer = true;
            } else {
                any_active_timer = true;
            }
        }
        if (peer->copied_until_ms > 0) {
            if (now >= peer->copied_until_ms) {
                peer->copied_until_ms = 0;
                p->dirty = true;
            } else {
                any_active_timer = true;
            }
        }
        if (peer->wake_feedback_until_ms > 0) {
            if (now >= peer->wake_feedback_until_ms) {
                peer->wake_feedback_until_ms = 0;
                peer->wake_feedback[0] = '\0';
                p->dirty = true;
            } else {
                any_active_timer = true;
            }
        }
    }

    bool any_clip_pending = false;
    tr_panel_poll_pending_clips(p, now, &any_clip_pending);
    tr_panel_poll_wake_result(p, now);
    tr_panel_poll_update_result(p);
    tr_panel_poll_autostart_result(p);
    tr_panel_poll_peer_probe_result(p);
    if (p->cfg.fuzz_steps == 0 && p->configured && !p->probe_thread_active &&
        p->next_probe_ms > 0 && now >= p->next_probe_ms) {
        tr_panel_start_peer_probe_async(p);
    }
    tr_panel_poll_refresh_result(p);
    if (now - p->last_refresh_ms >= 4000) {
        if (!p->refresh_thread_active) {
            tr_panel_start_refresh_async(p);
        }
        p->last_refresh_ms = now;
    }

    if (out_timeout_ms) {
        *out_timeout_ms = any_clip_pending ? 20
                        : (any_active_timer || p->probe_thread_active || p->wake_thread_active ||
                           p->update_thread_active || p->refresh_thread_active ? 80 : 500);
    }
    return true;
}

static void panel_x11_cleanup(tr_wl_panel_t *p, panel_x11_t *x) {
    tr_panel_cleanup_pending_clips(p);
    tr_panel_cleanup_refresh(p);
    tr_panel_cleanup_autostart(p);
    tr_panel_cleanup_update(p);
    tr_panel_cleanup_wake(p);
    if (p->probe_thread_active) {
        atomic_store(&p->probe_stop, true);
        pthread_join(p->probe_thread, NULL);
        p->probe_thread_active = false;
    }
    if (p->probe_mu_init) {
        pthread_mutex_destroy(&p->probe_mu);
        p->probe_mu_init = false;
    }
    if (p->wake_evfd >= 0) {
        close(p->wake_evfd);
        p->wake_evfd = -1;
    }
    if (p->inotify_fd >= 0) {
        close(p->inotify_fd);
        p->inotify_fd = -1;
    }
    if (x->img) {
        x->img->data = NULL;
        XDestroyImage(x->img);
        x->img = NULL;
    }
    free(x->pixels);
    x->pixels = NULL;
    if (x->gc) {
        XFreeGC(x->dpy, x->gc);
        x->gc = NULL;
    }
    if (x->cur_default) {
        XFreeCursor(x->dpy, x->cur_default);
        x->cur_default = 0;
    }
    if (x->cur_hand) {
        XFreeCursor(x->dpy, x->cur_hand);
        x->cur_hand = 0;
    }
    if (x->win) {
        XDestroyWindow(x->dpy, x->win);
        x->win = 0;
    }
    if (x->dpy) {
        XFlush(x->dpy);
        XCloseDisplay(x->dpy);
        x->dpy = NULL;
    }
    tr_panel_gfx_unload(&p->gfx);
}

int tr_panel_run_x11(const tr_panel_config_t *cfg) {
    tr_wl_panel_t p;
    memset(&p, 0, sizeof(p));
    if (cfg) p.cfg = *cfg;
    p.width = TR_PANEL_DEFAULT_W;
    p.height = TR_PANEL_DEFAULT_H;
    p.scale = 1;
    p.running = true;
    p.inotify_fd = -1;
    p.wake_evfd = -1;
    p.wd_omarchy = -1;
    p.wd_current = -1;
    p.wd_theme = -1;
    p.is_hypr_session = false;

    panel_x11_t x;
    memset(&x, 0, sizeof(x));

    if (!tr_panel_gfx_load(&p.gfx)) {
        fprintf(stderr, "TailRemote Hub UI requires libcairo.so.2 (install cairo + pango).\n");
        return 1;
    }

    x.dpy = tr_x11_open();
    if (!x.dpy) {
        fprintf(stderr, "Could not open X11 display (is DISPLAY set?).\n");
        tr_panel_gfx_unload(&p.gfx);
        return 1;
    }
    XSetErrorHandler(panel_x11_xerror);
    x.screen = DefaultScreen(x.dpy);
    Window root = RootWindow(x.dpy, x.screen);

    tr_panel_load_theme(p.cfg.theme_path, &p.theme);
    tr_panel_build_palette(&p.theme, &p.pal);
    p.state.has_ai_cli = tr_omarchy_detect_ai_cli(p.state.ai_cli_name, sizeof(p.state.ai_cli_name));
    if (p.cfg.fuzz_steps == 0 &&
        (tr_settings_load_share_tab_is_direct() || !tr_tailscale_is_installed())) {
        p.state.share_tab = TR_TAB_DIRECT;
    }
    p.wake_evfd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (pthread_mutex_init(&p.wake_mu, NULL) == 0) p.wake_mu_init = true;
    if (pthread_mutex_init(&p.update_mu, NULL) == 0) p.update_mu_init = true;
    if (pthread_mutex_init(&p.autostart_mu, NULL) == 0) p.autostart_mu_init = true;
    if (pthread_mutex_init(&p.refresh_mu, NULL) == 0) p.refresh_mu_init = true;
    const char *no_probe_env = getenv("TAILREMOTE_PANEL_NO_PEER_PROBE");
    bool enable_peer_probe = (p.cfg.fuzz_steps == 0) && (!no_probe_env || no_probe_env[0] == '\0');
    if (enable_peer_probe) {
        if (pthread_mutex_init(&p.probe_mu, NULL) == 0) p.probe_mu_init = true;
        atomic_init(&p.probe_stop, false);
        p.state.peers_scanning = true;
        p.next_probe_ms = tr_panel_monotonic_ms();
    }
    if (p.cfg.fuzz_steps > 0) {
        tr_panel_refresh_live_state(&p.state, p.cfg.host_port, true);
    } else {
        tr_panel_init_state_defaults(&p.state);
    }
    tr_panel_apply_preview_update_sheet(&p.state, p.cfg.preview_update_sheet);
    p.compositor_sized = false;
    p.state.server_decorations = true;
    p.state.shadow_pad = 0;
    tr_panel_preferred_size(&p.state, &p.width, &p.height);
    tr_panel_compute_layout(&p.gfx, p.width, p.height, &p.state, &p.layout);
    p.last_refresh_ms = tr_panel_monotonic_ms();
    if (p.cfg.fuzz_steps == 0) {
        tr_panel_start_refresh_async(&p);
    }
    tr_panel_theme_watch_init(&p);

    int sw = DisplayWidth(x.dpy, x.screen);
    int sh = DisplayHeight(x.dpy, x.screen);
    int wx = (sw > p.width) ? (sw - p.width) / 2 : 0;
    int wy = (sh > p.height) ? (sh - p.height) / 2 : 0;

    XSetWindowAttributes attrs;
    memset(&attrs, 0, sizeof(attrs));
    attrs.background_pixel = BlackPixel(x.dpy, x.screen);
    attrs.event_mask = ExposureMask | StructureNotifyMask | PointerMotionMask |
                       ButtonPressMask | ButtonReleaseMask | KeyPressMask |
                       EnterWindowMask | LeaveWindowMask;
    x.win = XCreateWindow(x.dpy, root, wx, wy, (unsigned)p.width, (unsigned)p.height, 0,
                          DefaultDepth(x.dpy, x.screen), InputOutput,
                          DefaultVisual(x.dpy, x.screen),
                          CWBackPixel | CWEventMask, &attrs);
    if (!x.win) {
        panel_x11_cleanup(&p, &x);
        return 1;
    }
    XStoreName(x.dpy, x.win, "TailRemote");
    x.wm_delete = XInternAtom(x.dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(x.dpy, x.win, &x.wm_delete, 1);
    XSizeHints *hints = XAllocSizeHints();
    if (hints) {
        hints->flags = PMinSize | PMaxSize;
        hints->min_width = hints->max_width = p.width;
        hints->min_height = hints->max_height = p.height;
        XSetWMNormalHints(x.dpy, x.win, hints);
        XFree(hints);
    }
    x.gc = XCreateGC(x.dpy, x.win, 0, NULL);
    x.cur_default = XCreateFontCursor(x.dpy, XC_left_ptr);
    x.cur_hand = XCreateFontCursor(x.dpy, XC_hand2);
    x.has_hand = (x.cur_default && x.cur_hand);
    if (x.has_hand) {
        XDefineCursor(x.dpy, x.win, x.cur_default);
    }
    XMapWindow(x.dpy, x.win);
    XFlush(x.dpy);
    x.win_w = p.width;
    x.win_h = p.height;
    p.configured = true;
    p.dirty = true;

    g_panel_x11_stop = 0;
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_panel_x11_signal;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    int x_fd = ConnectionNumber(x.dpy);
    while (p.running && !g_panel_x11_stop) {
        panel_x11_process_events(&x, &p);
        if (!p.running) break;

        int timeout_ms = 500;
        panel_x11_tick(&p, &timeout_ms);

        if (p.dirty && p.configured) {
            panel_x11_draw(&x, &p);
        }

        struct pollfd pfds[3];
        nfds_t nfds = 0;
        int x_idx = -1, ino_idx = -1, wake_idx = -1;
        if (XPending(x.dpy) == 0) {
            x_idx = (int)nfds;
            pfds[nfds].fd = x_fd;
            pfds[nfds].events = POLLIN;
            pfds[nfds].revents = 0;
            nfds++;
            if (p.inotify_fd >= 0) {
                ino_idx = (int)nfds;
                pfds[nfds].fd = p.inotify_fd;
                pfds[nfds].events = POLLIN;
                pfds[nfds].revents = 0;
                nfds++;
            }
            if (p.wake_evfd >= 0) {
                wake_idx = (int)nfds;
                pfds[nfds].fd = p.wake_evfd;
                pfds[nfds].events = POLLIN;
                pfds[nfds].revents = 0;
                nfds++;
            }
            int pr = poll(pfds, nfds, timeout_ms);
            if (pr < 0 && errno != EINTR) break;
            if (pr > 0) {
                if (ino_idx >= 0 && (pfds[ino_idx].revents & POLLIN)) {
                    tr_panel_theme_watch_handle(&p);
                }
                if (wake_idx >= 0 && (pfds[wake_idx].revents & POLLIN)) {
                    uint64_t v = 0;
                    ssize_t rr = read(p.wake_evfd, &v, sizeof(v));
                    (void)rr;
                }
            }
            (void)x_idx;
        } else {
            struct timespec ts = { .tv_sec = 0, .tv_nsec = 20 * 1000 * 1000 };
            nanosleep(&ts, NULL);
        }
    }

    panel_x11_cleanup(&p, &x);
    return 0;
}

#else

int tr_panel_run_x11(const tr_panel_config_t *cfg) {
    (void)cfg;
    return 1;
}

#endif /* TAILREMOTE_HAS_X11 */
