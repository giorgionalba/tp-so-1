// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include "view_sync.h"

#include "timespec_util.h"

#include <errno.h>
#include <time.h>

#define VIEW_LIVENESS_CHECK_MS 250

static int realtime_deadline(unsigned int ms, struct timespec *deadline) {
    struct timespec now;
    if (realtime_now(&now) == -1) {
        return -1;
    }

    *deadline = timespec_add(now, ms_to_timespec(ms));
    return 0;
}

static int wait_view_done(GameSync *sync, pid_t view_pid, bool *view_gone) {
    *view_gone = false;

    for (;;) {
        bool exited;
        if (view_has_exited(view_pid, &exited) == -1) {
            return -1;
        }
        if (exited) {
            *view_gone = true;
            return 0;
        }

        struct timespec deadline;
        if (realtime_deadline(VIEW_LIVENESS_CHECK_MS, &deadline) == -1) {
            return -1;
        }

        if (sem_timedwait(&sync->view_done, &deadline) == 0) {
            return 0;
        }

        if (errno != EINTR && errno != ETIMEDOUT) {
            return -1;
        }
    }
}

void view_notifier_init(ViewNotifier *view, pid_t view_pid, unsigned int delay_ms) {
    view->pid = view_pid;
    view->delay_ms = delay_ms;
    view->gone = false;
}

int view_notify(GameSync *sync, ViewNotifier *view) {
    if (view->pid == NO_VIEW_PID || view->gone) {
        return 0;
    }

    if (sem_post(&sync->view_notify) == -1) {
        return -1;
    }

    if (wait_view_done(sync, view->pid, &view->gone) == -1) {
        return -1;
    }
    if (view->gone) {
        return 0;
    }

    struct timespec delay = ms_to_timespec(view->delay_ms);
    if (nanosleep(&delay, NULL) == -1 && errno != EINTR) {
        return -1;
    }

    return 0;
}
