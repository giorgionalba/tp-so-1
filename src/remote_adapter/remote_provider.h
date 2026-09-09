#ifndef REMOTE_PROVIDER_H
#define REMOTE_PROVIDER_H

#include "adapter_loop.h"


typedef struct {
    int fd;
} RemoteProvider;

MoveProvider remote_provider_make(RemoteProvider *context);

#endif
