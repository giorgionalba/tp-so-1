#ifndef VIEW_SYNC_H
#define VIEW_SYNC_H

#include "chompchamps.h"
#include "children/view.h"

#include <stdbool.h>
#include <sys/types.h>

typedef struct {
    pid_t pid; /* NO_VIEW_PID si se corrio sin -v */
    unsigned int delay_ms;
    bool gone;
} ViewNotifier;

void view_notifier_init(ViewNotifier *view, pid_t view_pid, unsigned int delay_ms);
int view_notify(GameSync *sync, ViewNotifier *view);

#endif
