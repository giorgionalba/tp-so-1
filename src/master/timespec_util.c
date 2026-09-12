// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include "timespec_util.h"

int monotonic_now(struct timespec *ts) {
    return clock_gettime(CLOCK_MONOTONIC, ts) == -1 ? -1 : 0;
}

int realtime_now(struct timespec *ts) {
    return clock_gettime(CLOCK_REALTIME, ts) == -1 ? -1 : 0;
}

struct timespec ms_to_timespec(unsigned int ms) {
    struct timespec ts = {
        .tv_sec = ms / MS_PER_SEC,
        .tv_nsec = (long)(ms % MS_PER_SEC) * NS_PER_MS,
    };
    return ts;
}

struct timespec timespec_add_sec(struct timespec ts, unsigned int seconds) {
    ts.tv_sec += seconds;
    return ts;
}

struct timespec timespec_add(struct timespec a, struct timespec b) {
    struct timespec result;
    result.tv_sec = a.tv_sec + b.tv_sec;
    result.tv_nsec = a.tv_nsec + b.tv_nsec;
    if (result.tv_nsec >= NS_PER_SEC) {
        result.tv_sec++;
        result.tv_nsec -= NS_PER_SEC;
    }
    return result;
}

struct timespec timespec_sub(struct timespec a, struct timespec b) {
    struct timespec result;
    result.tv_sec = a.tv_sec - b.tv_sec;
    result.tv_nsec = a.tv_nsec - b.tv_nsec;
    if (result.tv_nsec < 0) {
        result.tv_sec--;
        result.tv_nsec += NS_PER_SEC;
    }
    return result;
}

bool timespec_ge(struct timespec a, struct timespec b) {
    if (a.tv_sec != b.tv_sec) {
        return a.tv_sec > b.tv_sec;
    }
    return a.tv_nsec >= b.tv_nsec;
}
