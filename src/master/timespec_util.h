#ifndef TIMESPEC_UTIL_H
#define TIMESPEC_UTIL_H

#include <stdbool.h>
#include <time.h>

#define NSEC_PER_SEC 1000000000L
#define MS_PER_SEC 1000
#define NS_PER_MS 1000000L

int monotonic_now(struct timespec *ts);
int realtime_now(struct timespec *ts);

struct timespec ms_to_timespec(unsigned int ms);
struct timespec timespec_add_sec(struct timespec ts, unsigned int seconds);
struct timespec timespec_add(struct timespec a, struct timespec b);
struct timespec timespec_sub(struct timespec a, struct timespec b);
bool timespec_ge(struct timespec a, struct timespec b);

#endif
