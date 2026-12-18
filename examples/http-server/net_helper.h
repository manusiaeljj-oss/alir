#ifndef ALIR_NET_HELPER_H
#define ALIR_NET_HELPER_H

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdint.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

int net_ignore_sigpipe(void);
int net_socket(void);
int net_bind_listen(int64_t sockfd, int64_t port, int64_t backlog);
int net_accept(int64_t listenfd);
int net_read(int64_t fd, void *buf, int64_t cap);
int net_write(int64_t fd, void *buf, int64_t len);
int net_write_teks(int64_t fd, int64_t teks_ptr, int64_t len);
int net_close(int64_t fd);
int net_bind_port(int64_t sockfd);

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
    struct timeval tv;
    if (listenfd < 0) {
        return -1;
    }
    do {
        cfd = accept((int)listenfd, NULL, NULL);
    } while (cfd < 0 && errno == EINTR);
    if (cfd >= 0) {
        tv.tv_sec = 5;
        tv.tv_usec = 0;
        (void)setsockopt(cfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    }
    return cfd;
}

int net_read(int64_t fd, void *buf, int64_t cap) {
    ssize_t n;
    if (fd < 0 || buf == NULL || cap <= 0) {
        return -1;
    }
    do {
        n = read((int)fd, buf, (size_t)cap);
    } while (n < 0 && errno == EINTR);
    if (n < 0) {
        return -1;
    }
    return (int)n;
}

static int net_write_all(int fd, const char *p, size_t total) {
    size_t sent = 0;
    while (sent < total) {
        ssize_t n = send(fd, p + sent, total - sent, MSG_NOSIGNAL);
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
    return close((int)fd);
}

#endif
