#ifndef ALIR_NET_HELPER_H
#define ALIR_NET_HELPER_H

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdint.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

/* Dengan -std=c11 (mode ketat) glibc menyembunyikan clock_gettime dan
 * CLOCK_MONOTONIC, dan makro fitur tidak bisa diaktifkan dari sini karena
 * header sistem sudah di-include oleh kode hasil generate.  Deklarasikan
 * keduanya bila belum ada; nilai 1 adalah CLOCK_MONOTONIC di Linux. */
#ifndef CLOCK_MONOTONIC
#define CLOCK_MONOTONIC 1
#endif
extern int clock_gettime(int clock_id, struct timespec *tp);

int net_ignore_sigpipe(void);
int net_socket(void);
int net_bind_listen(int64_t sockfd, int64_t port, int64_t backlog);
int net_accept(int64_t listenfd);
int net_set_deadline(int64_t fd, int64_t timeout_ms);
int net_read(int64_t fd, void *buf, int64_t cap);
int net_write(int64_t fd, void *buf, int64_t len);
int net_write_teks(int64_t fd, int64_t teks_ptr, int64_t len);
int net_close(int64_t fd);
int net_bind_port(int64_t sockfd);

/* The example server is single-threaded: at most one accepted connection is
 * active at a time.  Track its absolute monotonic deadline and apply the
 * remaining budget to both reads and writes, so a slowloris client cannot
 * reset the budget by dripping bytes just before each per-read timeout.
 *
 * The deadline fields are thread-local so a future multi-threaded server does
 * not share one connection's deadline across threads.  A connection's deadline
 * does not migrate between threads: a worker that receives an already-accepted
 * fd from another thread must call net_set_deadline(fd, timeout_ms) on that
 * worker thread before net_read/net_write.  Closing a socket from another
 * thread also cannot clear this thread's deadline entry. */
static _Thread_local int net_deadline_fd = -1;
static _Thread_local int64_t net_deadline_ms = 0;

static int64_t net_now_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return (int64_t)ts.tv_sec * 1000 + (int64_t)(ts.tv_nsec / 1000000);
}

static int net_apply_timeout(int fd, int option) {
    int64_t remaining;
    struct timeval tv;
    if (net_deadline_fd != fd || net_deadline_ms <= 0) {
        return 0;
    }
    remaining = net_deadline_ms - net_now_ms();
    if (remaining <= 0) {
        return -1;
    }
    tv.tv_sec = (time_t)(remaining / 1000);
    tv.tv_usec = (suseconds_t)((remaining % 1000) * 1000);
    if (tv.tv_sec == 0 && tv.tv_usec == 0) {
        tv.tv_usec = 1000;
    }
    if (setsockopt(fd, SOL_SOCKET, option, &tv, sizeof(tv)) < 0) {
        return -1;
    }
    return 0;
}

int net_ignore_sigpipe(void) {
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        return -1;
    }
    return 0;
}

int net_socket(void) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return -1;
    }
    int yes = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

int net_bind_listen(int64_t sockfd, int64_t port, int64_t backlog) {
    struct sockaddr_in addr;
    if (sockfd < 0 || port < 0 || port > 65535 || backlog <= 0) {
        return -1;
    }
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    for (int i = 0; i < 8; i++) {
        addr.sin_zero[i] = 0;
    }
    if (bind((int)sockfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        return -1;
    }
    if (listen((int)sockfd, (int)backlog) < 0) {
        return -1;
    }
    return 0;
}

int net_bind_port(int64_t sockfd) {
    struct sockaddr_in addr;
    socklen_t len = sizeof(addr);
    if (sockfd < 0) {
        return -1;
    }
    if (getsockname((int)sockfd, (struct sockaddr *)&addr, &len) < 0) {
        return -1;
    }
    return (int)ntohs(addr.sin_port);
}

int net_accept(int64_t listenfd) {
    int cfd;
    if (listenfd < 0) {
        return -1;
    }
    do {
        cfd = accept((int)listenfd, NULL, NULL);
    } while (cfd < 0 && errno == EINTR);
    if (cfd >= 0) {
        net_deadline_fd = cfd;
        net_deadline_ms = net_now_ms() + 5000;
    }
    return cfd;
}

int net_set_deadline(int64_t fd, int64_t timeout_ms) {
    if (fd < 0 || timeout_ms <= 0 || timeout_ms > 600000) {
        return -1;
    }
    if (net_deadline_fd != (int)fd) {
        return -1;
    }
    net_deadline_ms = net_now_ms() + timeout_ms;
    return 0;
}

int net_read(int64_t fd, void *buf, int64_t cap) {
    ssize_t n;
    if (fd < 0 || buf == NULL || cap <= 0) {
        return -1;
    }
    for (;;) {
        if (net_apply_timeout((int)fd, SO_RCVTIMEO) < 0) {
            return -1;
        }
        n = read((int)fd, buf, (size_t)cap);
        if (n < 0 && errno == EINTR) {
            continue;
        }
        break;
    }
    if (n < 0) {
        return -1;
    }
    return (int)n;
}

static int net_write_all(int fd, const char *p, size_t total) {
    size_t sent = 0;
    while (sent < total) {
        ssize_t n;
        if (net_apply_timeout(fd, SO_SNDTIMEO) < 0) {
            return -1;
        }
        n = send(fd, p + sent, total - sent, MSG_NOSIGNAL);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (n == 0) {
            return -1;
        }
        sent += (size_t)n;
    }
    return (int)sent;
}

int net_write(int64_t fd, void *buf, int64_t len) {
    if (fd < 0 || buf == NULL || len < 0) {
        return -1;
    }
    return net_write_all((int)fd, (const char *)buf, (size_t)len);
}

int net_write_teks(int64_t fd, int64_t teks_ptr, int64_t len) {
    const char *p = (const char *)(intptr_t)teks_ptr;
    if (fd < 0 || p == NULL || len < 0) {
        return -1;
    }
    return net_write_all((int)fd, p, (size_t)len);
}

int net_close(int64_t fd) {
    if (fd < 0) {
        return -1;
    }
    if (net_deadline_fd == (int)fd) {
        net_deadline_fd = -1;
        net_deadline_ms = 0;
    }
    return close((int)fd);
}

#endif
