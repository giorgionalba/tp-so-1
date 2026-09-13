#ifndef NET_H
#define NET_H

#include <stddef.h>

int net_listen(unsigned short port);

int net_accept(int listen_fd, unsigned int timeout_sec);

int net_connect(const char *host, unsigned short port);

int send_all(int fd, const void *buf, size_t len);
int recv_all(int fd, void *buf, size_t len);

#endif
