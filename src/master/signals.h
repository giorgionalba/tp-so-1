#ifndef SIGNALS_H
#define SIGNALS_H

#include <signal.h>
#include <stdbool.h>

int signals_setup(void);
bool signals_got_sigterm(void);
unsigned long signals_sigusr1_count(void);
bool signals_pending(unsigned long handled_sigusr1_count);
int signals_block(sigset_t *old_mask);
int signals_unblock(void);

#endif
