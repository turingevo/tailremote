#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "tr_clipboard_x11.h"

#ifdef TAILREMOTE_HAS_X11

#include "tr_proc.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

enum {
    TR_CLIP_X11_TIMEOUT_MS = 1500,
    TR_CLIP_X11_MAX_BYTES  = 16 * 1024 * 1024,
    TR_CLIP_X11_TYPES_CAP  = 8192,
};

static int64_t clip_mono_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return (int64_t)ts.tv_sec * 1000LL + (int64_t)(ts.tv_nsec / 1000000LL);
}

static void set_nonblock(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0) {
        (void)fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    }
}

static void set_cloexec(int fd) {
    int flags = fcntl(fd, F_GETFD, 0);
    if (flags >= 0) {
        (void)fcntl(fd, F_SETFD, flags | FD_CLOEXEC);
    }
}

static bool list_contains(const char *buf, const char *target) {
    if (!buf || !target || !target[0]) {
        return false;
    }
    size_t tlen = strlen(target);
    const char *p = buf;
    while (*p) {
        const char *nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);
        while (len > 0 && (p[len - 1] == '\r' || p[len - 1] == ' ')) {
            len--;
        }
        if (len == tlen && strncmp(p, target, tlen) == 0) {
            return true;
        }
        if (!nl) {
            break;
        }
        p = nl + 1;
    }
    return false;
}

static int xclip_capture(const char *const argv[], size_t max_bytes,
                         uint8_t **data_out, size_t *len_out) {
    char *buf = NULL;
    size_t len = 0;
    int exit_code = -1;
    int rc = tr_proc_capture(argv, TR_CLIP_X11_TIMEOUT_MS, max_bytes, false,
                             &buf, &len, &exit_code);
    if (rc != 0 || exit_code != 0) {
        free(buf);
        *data_out = NULL;
        *len_out = 0;
        return -1;
    }
    *data_out = (uint8_t *)buf;
    if (len_out) {
        *len_out = len;
    }
    return 0;
}

int tr_clipboard_x11_read(char *mime_out, size_t mime_cap,
                          uint8_t **data_out, size_t *len_out) {
    if (!data_out || !len_out) {
        return -1;
    }
    *data_out = NULL;
    *len_out = 0;

    const char *targv[] = {"xclip", "-selection", "clipboard", "-o", "-t", "TARGETS", NULL};
    uint8_t *types_buf = NULL;
    size_t types_len = 0;
    const char *types = NULL;
    (void)types_len;
    if (xclip_capture(targv, TR_CLIP_X11_TYPES_CAP, &types_buf, &types_len) == 0 &&
        types_buf != NULL) {
        types = (const char *)types_buf;
        if (list_contains(types, "x-kde-passwordManagerHint")) {
            free(types_buf);
            return -1;
        }
    }

    char preferred[128] = {0};
    if (mime_out && mime_cap > 0 && mime_out[0]) {
        snprintf(preferred, sizeof(preferred), "%s", mime_out);
    }

    static const char *const k_candidates[] = {
        "text/plain;charset=utf-8",
        "UTF8_STRING",
        "text/plain",
        "STRING",
        "TEXT",
        "image/png",
        "text/html",
    };

    char target[128] = {0};
    if (types) {
        if (preferred[0] && list_contains(types, preferred)) {
            snprintf(target, sizeof(target), "%s", preferred);
        } else {
            for (size_t i = 0; i < sizeof(k_candidates) / sizeof(k_candidates[0]); ++i) {
                if (list_contains(types, k_candidates[i])) {
                    snprintf(target, sizeof(target), "%s", k_candidates[i]);
                    break;
                }
            }
        }
    }
    free(types_buf);

    int rc = -1;
    char chosen[128] = {0};
    if (target[0]) {
        const char *rargv[] = {"xclip", "-selection", "clipboard", "-o", "-t", target, NULL};
        rc = xclip_capture(rargv, TR_CLIP_X11_MAX_BYTES, data_out, len_out);
        if (rc == 0) {
            snprintf(chosen, sizeof(chosen), "%s", target);
        }
    }
    if (rc != 0) {
        const char *rargv[] = {"xclip", "-selection", "clipboard", "-o", NULL};
        rc = xclip_capture(rargv, TR_CLIP_X11_MAX_BYTES, data_out, len_out);
        if (rc == 0) {
            snprintf(chosen, sizeof(chosen), "%s", "UTF8_STRING");
        }
    }

    if (rc == 0 && mime_out && mime_cap > 0) {
        if (strcmp(chosen, "UTF8_STRING") == 0 || strcmp(chosen, "STRING") == 0 ||
            strcmp(chosen, "TEXT") == 0 || strcmp(chosen, "text/plain") == 0) {
            snprintf(mime_out, mime_cap, "%s", "text/plain;charset=utf-8");
        } else {
            snprintf(mime_out, mime_cap, "%s", chosen);
        }
    }
    return rc;
}

int tr_clipboard_x11_write(const char *mime, const uint8_t *data, size_t len) {
    if (!data && len > 0) {
        return -1;
    }
    if (len > TR_CLIP_X11_MAX_BYTES) {
        return -1;
    }

    char target[128];
    if (mime && strncmp(mime, "text/plain", 10) == 0) {
        snprintf(target, sizeof(target), "%s", "UTF8_STRING");
    } else if (mime && mime[0]) {
        snprintf(target, sizeof(target), "%s", mime);
    } else {
        snprintf(target, sizeof(target), "%s", "UTF8_STRING");
    }

    int pipefd[2];
    if (pipe(pipefd) != 0) {
        return -1;
    }
    set_cloexec(pipefd[0]);
    set_cloexec(pipefd[1]);

    pid_t pid = fork();
    if (pid < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        return -1;
    }

    if (pid == 0) {
        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) {
            (void)dup2(devnull, STDOUT_FILENO);
            (void)dup2(devnull, STDERR_FILENO);
            if (devnull > 2) {
                close(devnull);
            }
        }
        (void)dup2(pipefd[0], STDIN_FILENO);
        close(pipefd[0]);
        close(pipefd[1]);
        tr_proc_close_fds_from(3);

        char *argv[] = {"xclip", "-selection", "clipboard", "-i", "-t", target, NULL};
        execvp(argv[0], argv);
        _exit(127);
    }

    close(pipefd[0]);
    set_nonblock(pipefd[1]);

    sigset_t sigpipe_set;
    sigset_t old_mask;
    sigemptyset(&sigpipe_set);
    sigaddset(&sigpipe_set, SIGPIPE);
    const bool masked = (pthread_sigmask(SIG_BLOCK, &sigpipe_set, &old_mask) == 0);

    const int64_t deadline = clip_mono_ms() + TR_CLIP_X11_TIMEOUT_MS;
    size_t written = 0;
    bool write_ok = true;
    while (written < len) {
        int64_t rem = deadline - clip_mono_ms();
        if (rem <= 0) {
            write_ok = false;
            break;
        }
        struct pollfd pfd = { .fd = pipefd[1], .events = POLLOUT, .revents = 0 };
        int pr = poll(&pfd, 1, (int)rem);
        if (pr < 0) {
            if (errno == EINTR) {
                continue;
            }
            write_ok = false;
            break;
        }
        if (pr == 0) {
            write_ok = false;
            break;
        }
        if (pfd.revents & POLLOUT) {
            ssize_t n = write(pipefd[1], data + written, len - written);
            if (n > 0) {
                written += (size_t)n;
            } else if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                write_ok = false;
                break;
            }
        } else if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
            write_ok = false;
            break;
        }
    }
    close(pipefd[1]);

    if (masked) {
        struct timespec zero = {0, 0};
        while (sigtimedwait(&sigpipe_set, NULL, &zero) > 0) {
        }
        (void)pthread_sigmask(SIG_SETMASK, &old_mask, NULL);
    }

    if (!write_ok) {
        (void)kill(pid, SIGKILL);
        while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {
        }
        return -1;
    }

    int status = 0;
    const int64_t reap_deadline = clip_mono_ms() + 300;
    for (;;) {
        pid_t r = waitpid(pid, &status, WNOHANG);
        if (r == pid) {
            break;
        }
        if (r < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (clip_mono_ms() >= reap_deadline) {
            (void)kill(pid, SIGKILL);
            while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
            }
            return -1;
        }
        struct timespec nap = { .tv_sec = 0, .tv_nsec = 5 * 1000 * 1000 };
        nanosleep(&nap, NULL);
    }
    return (WIFEXITED(status) && WEXITSTATUS(status) == 0) ? 0 : -1;
}

#else

int tr_clipboard_x11_read(char *mime_out, size_t mime_cap,
                          uint8_t **data_out, size_t *len_out) {
    (void)mime_out; (void)mime_cap;
    if (data_out) *data_out = NULL;
    if (len_out) *len_out = 0;
    return -1;
}

int tr_clipboard_x11_write(const char *mime, const uint8_t *data, size_t len) {
    (void)mime; (void)data; (void)len;
    return -1;
}

#endif /* TAILREMOTE_HAS_X11 */
