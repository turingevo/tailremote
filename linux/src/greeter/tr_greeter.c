#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "tr_greeter.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifdef __linux__
#include <sys/prctl.h>
#endif

#include <X11/Xlib.h>

#ifdef TAILREMOTE_HAS_SDBUS
#include <systemd/sd-login.h>
#endif

#include "tr_proc.h"

#define TR_GREETER_PORT 7442
#define TR_GREETER_HTTPS_PORT 7443
#define TR_GREETER_CONFIG_DIR "/run/tailremote-greeter/config"
#define TR_GREETER_RUNTIME_DIR "/run/tailremote-greeter/runtime"
#define TR_GREETER_BASE_DIR "/run/tailremote-greeter"
#define TR_GREETER_MAX_AUTH 16
#define TR_GREETER_MAX_DISPLAYS 12

static volatile sig_atomic_t g_greeter_stop = 0;

static void on_greeter_signal(int sig) {
    (void)sig;
    g_greeter_stop = 1;
}

static int64_t greeter_now_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (int64_t)ts.tv_sec * 1000LL + (int64_t)(ts.tv_nsec / 1000000LL);
}

static void greeter_sleep_ms(int ms) {
    struct timespec ts = { .tv_sec = ms / 1000, .tv_nsec = (long)(ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

static uid_t greeter_gdm_uid(void) {
    static uid_t cached = (uid_t)-1;
    if (cached != (uid_t)-1) return cached;
    cached = 0;
    FILE *f = fopen("/etc/passwd", "r");
    if (f) {
        char line[512];
        while (fgets(line, sizeof(line), f)) {
            if (strncmp(line, "gdm:", 4) == 0) {
                const char *p = strchr(line, ':');
                if (p) {
                    p = strchr(p + 1, ':');
                    if (p) cached = (uid_t)strtoul(p + 1, NULL, 10);
                }
                break;
            }
        }
        fclose(f);
    }
    return cached;
}

static bool greeter_tailscale_ready(void) {
    const char *ts = "/usr/bin/tailscale";
    if (access(ts, X_OK) != 0) return true; /* no Tailscale: let host decide */
    const char *argv[] = { ts, "status", "--json", NULL };
    char *out = NULL;
    size_t len = 0;
    int rc = tr_proc_capture(argv, 2500, 1024 * 1024, false, &out, &len, NULL);
    if (rc != 0 || !out) {
        free(out);
        return false;
    }
    bool ready = false;
    const char *p = strstr(out, "\"BackendState\"");
    if (p) {
        p = strchr(p, ':');
        if (p) {
            p++;
            while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
            ready = (strncmp(p, "\"Running\"", 9) == 0);
        }
    }
    free(out);
    return ready;
}

static bool greeter_user_session_active(void) {
    uid_t gdm_uid = greeter_gdm_uid();
    bool active = false;
#ifdef TAILREMOTE_HAS_SDBUS
    char **sessions = NULL;
    int n = sd_get_sessions(&sessions);
    for (int i = 0; i < n; ++i) {
        const char *sid = sessions[i];
        if (!sid) continue;
        uid_t uid = 0;
        char *state = NULL;
        char *type = NULL;
        char *cls = NULL;
        if (sd_session_get_uid(sid, &uid) != 0) continue;
        if (uid == 0 || (gdm_uid && uid == gdm_uid)) continue;
        bool is_active_user = false;
        if (sd_session_get_state(sid, &state) == 0 && state && strcmp(state, "active") == 0) {
            bool class_ok = true;
            if (sd_session_get_class(sid, &cls) == 0 && cls && cls[0] != '\0' &&
                strcmp(cls, "user") != 0) {
                class_ok = false;
            }
            if (class_ok && sd_session_get_type(sid, &type) == 0 && type &&
                (strcmp(type, "x11") == 0 || strcmp(type, "wayland") == 0)) {
                is_active_user = true;
            }
        }
        free(state);
        free(type);
        free(cls);
        if (is_active_user) {
            active = true;
            break;
        }
    }
    if (sessions) free(sessions);
#else
    (void)gdm_uid;
    char dirpath[] = "/run/user";
    /* Fallback: presence of a user runtime Xauthority */
    for (uid_t uid = 1000; uid < 65536; ++uid) {
        char p[PATH_MAX];
        struct stat st;
        snprintf(p, sizeof(p), "/run/user/%u/gdm/Xauthority", (unsigned)uid);
        if (stat(p, &st) == 0) { active = true; break; }
        snprintf(p, sizeof(p), "/run/user/%u/bus", (unsigned)uid);
        if (stat(p, &st) == 0) { active = true; break; }
    }
    (void)dirpath;
#endif
    return active;
}

static void greeter_add_auth(const char *path, char auths[][PATH_MAX], int *count) {
    if (!path || !path[0] || *count >= TR_GREETER_MAX_AUTH) return;
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode) || access(path, R_OK) != 0) return;
    for (int i = 0; i < *count; ++i) {
        if (strcmp(auths[i], path) == 0) return;
    }
    snprintf(auths[(*count)++], PATH_MAX, "%s", path);
}

static void greeter_collect_auths(char auths[][PATH_MAX], int *count) {
    *count = 0;
    uid_t gdm_uid = greeter_gdm_uid();
    char path[PATH_MAX];

    if (gdm_uid) {
        snprintf(path, sizeof(path), "/run/user/%u/gdm/Xauthority", (unsigned)gdm_uid);
        greeter_add_auth(path, auths, count);
    }
    const char *run_user = "/run/user";
    DIR *d = opendir(run_user);
    if (d) {
        struct dirent *ent;
        while ((ent = readdir(d)) != NULL && *count < TR_GREETER_MAX_AUTH) {
            if (ent->d_name[0] < '0' || ent->d_name[0] > '9') continue;
            snprintf(path, sizeof(path), "/run/user/%s/gdm/Xauthority", ent->d_name);
            struct stat st;
            if (stat(path, &st) == 0 && gdm_uid && st.st_uid == gdm_uid) {
                greeter_add_auth(path, auths, count);
            }
        }
        closedir(d);
    }

    greeter_add_auth("/var/lib/gdm3/.Xauthority", auths, count);
    const char *legacy_roots[] = { "/run/gdm3", "/run/gdm", "/var/run/gdm3", "/var/run/gdm" };
    for (size_t i = 0; i < sizeof(legacy_roots) / sizeof(legacy_roots[0]); ++i) {
        DIR *rd = opendir(legacy_roots[i]);
        if (!rd) continue;
        struct dirent *e;
        while ((e = readdir(rd)) != NULL && *count < TR_GREETER_MAX_AUTH) {
            if (strncmp(e->d_name, "auth-for-gdm-", 13) != 0) continue;
            snprintf(path, sizeof(path), "%s/%s/database", legacy_roots[i], e->d_name);
            greeter_add_auth(path, auths, count);
        }
        closedir(rd);
    }
}

static bool greeter_find_display(char *display_out, size_t display_cap,
                                 char *auth_out, size_t auth_cap) {
    if (!display_out || display_cap == 0 || !auth_out || auth_cap == 0) return false;
    char auths[TR_GREETER_MAX_AUTH][PATH_MAX];
    int auth_count = 0;
    greeter_collect_auths(auths, &auth_count);
    if (auth_count <= 0) return false;

    uid_t gdm_uid = greeter_gdm_uid();
    bool found = false;
    for (int n = 0; n < TR_GREETER_MAX_DISPLAYS && !found; ++n) {
        char sock[PATH_MAX];
        snprintf(sock, sizeof(sock), "/tmp/.X11-unix/X%d", n);
        struct stat st;
        if (stat(sock, &st) != 0 || !S_ISSOCK(st.st_mode)) continue;
        if (gdm_uid && st.st_uid != gdm_uid) continue;
        char dname[32];
        snprintf(dname, sizeof(dname), ":%d", n);
        for (int a = 0; a < auth_count && !found; ++a) {
            setenv("XAUTHORITY", auths[a], 1);
            Display *dpy = XOpenDisplay(dname);
            if (!dpy) continue;
            XCloseDisplay(dpy);
            snprintf(display_out, display_cap, "%s", dname);
            snprintf(auth_out, auth_cap, "%s", auths[a]);
            found = true;
        }
    }
    return found;
}

static void greeter_prepare_dirs(void) {
    (void)mkdir(TR_GREETER_BASE_DIR, 0700);
    (void)chmod(TR_GREETER_BASE_DIR, 0700);
    (void)mkdir(TR_GREETER_CONFIG_DIR, 0700);
    (void)chmod(TR_GREETER_CONFIG_DIR, 0700);
    (void)mkdir(TR_GREETER_RUNTIME_DIR, 0700);
    (void)chmod(TR_GREETER_RUNTIME_DIR, 0700);
    char cfg_dir[PATH_MAX];
    snprintf(cfg_dir, sizeof(cfg_dir), "%s/tailremote", TR_GREETER_CONFIG_DIR);
    (void)mkdir(cfg_dir, 0700);
    (void)chmod(cfg_dir, 0700);

    /* Greeter host is Tailscale-only: keep Direct Network disabled. */
    char settings_path[PATH_MAX];
    snprintf(settings_path, sizeof(settings_path), "%s/settings.json", cfg_dir);
    const char *settings =
        "{\"directNetwork\":{\"enabled\":false,\"port\":7444,\"token\":\"\",\"ipv6\":false},"
        "\"shareTab\":\"direct\"}";
    int fd = open(settings_path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (fd >= 0) {
        ssize_t n = write(fd, settings, strlen(settings));
        (void)n;
        close(fd);
        (void)chmod(settings_path, 0600);
    }
}

static bool greeter_resolve_exe(char *out, size_t cap) {
    if (!out || cap == 0) return false;
    ssize_t n = readlink("/proc/self/exe", out, cap - 1);
    if (n <= 0 || (size_t)n >= cap) return false;
    out[n] = '\0';
    return true;
}

static pid_t greeter_spawn_host(const char *exe, const char *display, const char *auth) {
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
#ifdef __linux__
        (void)prctl(PR_SET_PDEATHSIG, SIGTERM);
#endif
        (void)setsid();
        setenv("DISPLAY", display, 1);
        setenv("XAUTHORITY", auth, 1);
        setenv("HOME", "/root", 1);
        setenv("XDG_CONFIG_HOME", TR_GREETER_CONFIG_DIR, 1);
        setenv("XDG_RUNTIME_DIR", TR_GREETER_RUNTIME_DIR, 1);
        setenv("XDG_SESSION_TYPE", "x11", 1);
        setenv("TAILREMOTE_X11_DISABLE_SHM", "1", 1);
        setenv("PATH", "/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin", 1);
        unsetenv("WAYLAND_DISPLAY");
        unsetenv("PULSE_SERVER");
        unsetenv("DBUS_SESSION_BUS_ADDRESS");

        char port_arg[16];
        snprintf(port_arg, sizeof(port_arg), "%d", TR_GREETER_PORT);
        const char *web_dir = getenv("TAILREMOTE_GREETER_WEB_DIR");
        if (!web_dir || !web_dir[0]) web_dir = "/usr/share/tailremote/web";

        const char *argv[] = {
            exe, "up",
            "--port", port_arg,
            "--keep-serve",
            "--web-dir", web_dir,
            NULL
        };
        tr_proc_close_fds_from(3);
        execv(exe, (char *const *)argv);
        _exit(127);
    }
    return pid;
}

static void greeter_stop_child(pid_t *pid) {
    if (!pid || *pid <= 0) return;
    pid_t p = *pid;
    *pid = 0;
    (void)kill(p, SIGTERM);
    for (int i = 0; i < 40; ++i) {
        int st = 0;
        pid_t r = waitpid(p, &st, WNOHANG);
        if (r == p || (r < 0 && errno != EINTR)) return;
        greeter_sleep_ms(50);
    }
    (void)kill(p, SIGKILL);
    while (waitpid(p, NULL, 0) < 0 && errno == EINTR) {
    }
}

int tr_greeter_run(void) {
    if (geteuid() != 0) {
        fprintf(stderr, "tailremote greeter-daemon must run as root.\n");
        return 1;
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_greeter_signal;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);
    signal(SIGHUP, SIG_IGN);

    char exe[PATH_MAX];
    if (!greeter_resolve_exe(exe, sizeof(exe))) {
        fprintf(stderr, "[greeter] cannot resolve executable path\n");
        return 1;
    }
    greeter_prepare_dirs();

    pid_t child = 0;
    int64_t restart_at_ms = 0;
    char child_display[32] = {0};
    char child_auth[PATH_MAX] = {0};
    fprintf(stderr, "[greeter] daemon started\n");

    while (!g_greeter_stop) {
        if (greeter_user_session_active()) {
            if (child > 0) {
                fprintf(stderr, "[greeter] user session active, stopping greeter host\n");
                greeter_stop_child(&child);
            }
            child_display[0] = '\0';
            child_auth[0] = '\0';
            greeter_sleep_ms(400);
            continue;
        }

        if (child > 0) {
            int st = 0;
            pid_t r = waitpid(child, &st, WNOHANG);
            if (r == child) {
                fprintf(stderr, "[greeter] greeter host exited (status=%d)\n", st);
                child = 0;
                restart_at_ms = greeter_now_ms() + 1000;
            }
        }

        int64_t now = greeter_now_ms();
        if (child <= 0 && now >= restart_at_ms) {
            char display[32] = {0};
            char auth[PATH_MAX] = {0};
            if (greeter_find_display(display, sizeof(display), auth, sizeof(auth)) &&
                greeter_tailscale_ready()) {
                pid_t p = greeter_spawn_host(exe, display, auth);
                if (p > 0) {
                    child = p;
                    snprintf(child_display, sizeof(child_display), "%s", display);
                    snprintf(child_auth, sizeof(child_auth), "%s", auth);
                    fprintf(stderr, "[greeter] started greeter host on display %s (auth=%s)\n",
                            display, auth);
                } else {
                    fprintf(stderr, "[greeter] failed to spawn greeter host: %s\n", strerror(errno));
                    restart_at_ms = now + 1000;
                }
            }
        }

        greeter_sleep_ms(300);
    }

    if (child > 0) {
        fprintf(stderr, "[greeter] daemon stopping, stopping greeter host\n");
        greeter_stop_child(&child);
    }
    return 0;
}
