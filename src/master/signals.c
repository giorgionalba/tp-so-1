// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include "signals.h"

#include <stddef.h>

static volatile sig_atomic_t got_sigterm = 0;
static volatile sig_atomic_t sigusr1_count = 0;

static sigset_t critical_section_signals;

static void sigterm_handler(int signum) {
    (void)signum;
    got_sigterm = 1;
}

static void sigusr1_handler(int signum) {
    (void)signum;
    sigusr1_count++;
}

static int install_handler(int signum, void (*handler)(int)) {
    struct sigaction action;
    action.sa_handler = handler;
    action.sa_flags = 0;
    if (sigemptyset(&action.sa_mask) == -1) {
        return -1;
    }

    return sigaction(signum, &action, NULL);
}

int signals_setup(void) {
    if (install_handler(SIGTERM, sigterm_handler) == -1) {
        return -1;
    }
    if (install_handler(SIGUSR1, sigusr1_handler) == -1) {
        return -1;
    }

    if (sigemptyset(&critical_section_signals) == -1 ||
        sigaddset(&critical_section_signals, SIGTERM) == -1 ||
        sigaddset(&critical_section_signals, SIGUSR1) == -1) {
        return -1;
    }

    return 0;
}

bool signals_got_sigterm(void) {
    return got_sigterm != 0;
}

unsigned long signals_sigusr1_count(void) {
    return (unsigned long)sigusr1_count;
}

bool signals_pending(unsigned long handled_sigusr1_count) {
    return signals_got_sigterm() || signals_sigusr1_count() != handled_sigusr1_count;
}

int signals_block(sigset_t *old_mask) {
    return sigprocmask(SIG_BLOCK, &critical_section_signals, old_mask);
}

int signals_unblock(void) {
    return sigprocmask(SIG_UNBLOCK, &critical_section_signals, NULL);
}
