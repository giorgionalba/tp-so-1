#include "net.h"

#include <errno.h>
#include <netdb.h>
#include <poll.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

/* Un solo remote_player por adapter, asi que no hace falta mas backlog. */
#define LISTEN_BACKLOG 1
/* Un puerto entra siempre en 5 digitos mas el terminador. */
#define PORT_STR_LEN 6
#define MS_PER_SEC 1000
/* Cada cuanto se reintenta conectar mientras el adapter no esta escuchando. */
#define CONNECT_RETRY_INTERVAL_SEC 1

static int close_and_restore_errno(int fd, int saved_errno) {
    close(fd);
    errno = saved_errno;
    return -1;
}

int net_listen(unsigned short port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1) {
        return -1;
    }

    /* SO_REUSEADDR: sin esto, volver a levantar el adapter en el mismo puerto
     * apenas termina una partida falla con EADDRINUSE mientras el socket
     * anterior sigue en TIME_WAIT. */
    int enable = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(enable)) == -1) {
        return close_and_restore_errno(fd, errno);
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        return close_and_restore_errno(fd, errno);
    }

    if (listen(fd, LISTEN_BACKLOG) == -1) {
        return close_and_restore_errno(fd, errno);
    }

    return fd;
}

int net_accept(int listen_fd, unsigned int timeout_sec) {
    struct pollfd waiting = {.fd = listen_fd, .events = POLLIN, .revents = 0};

    for (;;) {
        int ready = poll(&waiting, 1, (int)(timeout_sec * MS_PER_SEC));
        if (ready == -1) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (ready == 0) {
            errno = ETIMEDOUT;
            return -1;
        }

        int fd = accept(listen_fd, NULL, NULL);
        if (fd == -1 && errno == EINTR) {
            continue;
        }
        return fd;
    }
}

int net_connect(const char *host, unsigned short port) {
    char port_str[PORT_STR_LEN];
    snprintf(port_str, sizeof(port_str), "%hu", port);

    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    struct addrinfo *candidates;
    if (getaddrinfo(host, port_str, &hints, &candidates) != 0) {
        /* getaddrinfo no usa errno: se traduce a uno razonable para que el
         * llamador pueda reportar el fallo con strerror como el resto. */
        errno = EHOSTUNREACH;
        return -1;
    }

    int fd = -1;
    int last_errno = EHOSTUNREACH;
    for (struct addrinfo *ai = candidates; ai != NULL; ai = ai->ai_next) {
        fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (fd == -1) {
            last_errno = errno;
            continue;
        }
        if (connect(fd, ai->ai_addr, ai->ai_addrlen) == 0) {
            break;
        }
        last_errno = errno;
        close(fd);
        fd = -1;
    }

    freeaddrinfo(candidates);
    if (fd == -1) {
        errno = last_errno;
    }
    return fd;
}

int net_connect_retry(const char *host, unsigned short port, unsigned int timeout_sec) {
    unsigned int waited = 0;

    for (;;) {
        int fd = net_connect(host, port);
        if (fd != -1) {
            return fd;
        }
        if (waited >= timeout_sec) {
            /* Se conserva el errno del ultimo intento. */
            return -1;
        }
        sleep(CONNECT_RETRY_INTERVAL_SEC);
        waited += CONNECT_RETRY_INTERVAL_SEC;
    }
}

void net_close(int fd) {
    if (fd >= 0) {
        close(fd);
    }
}

int send_all(int fd, const void *buf, size_t len) {
    const unsigned char *bytes = buf;
    size_t sent = 0;

    while (sent < len) {
        /* MSG_NOSIGNAL: si el otro extremo ya cerro, se quiere EPIPE como
         * error normal y no que SIGPIPE mate al proceso. */
        ssize_t written = send(fd, bytes + sent, len - sent, MSG_NOSIGNAL);
        if (written == -1) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        sent += (size_t)written;
    }

    return 0;
}

int recv_all(int fd, void *buf, size_t len) {
    unsigned char *bytes = buf;
    size_t received = 0;

    while (received < len) {
        ssize_t n = recv(fd, bytes + received, len - received, 0);
        if (n == -1) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (n == 0) {
            errno = ECONNRESET;
            return -1;
        }
        received += (size_t)n;
    }

    return 0;
}
