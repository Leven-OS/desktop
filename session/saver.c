// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// Returns unused memory of background KDE programs once; loaded via 10-saver.conf
#include <malloc.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>

static void *undo(void *nothing)
{
    sleep(12);
    malloc_trim(0);
    return nothing;
}

__attribute__((constructor)) static void begin(void)
{
    // Applications started by the service must not inherit it
    unsetenv("LD_PRELOAD");
    if (!getenv("LEVEN_SESSION"))
        return;
    // Leave signals to the program
    sigset_t everything, original;
    sigfillset(&everything);
    pthread_sigmask(SIG_SETMASK, &everything, &original);
    pthread_t thread;
    if (pthread_create(&thread, NULL, undo, NULL) == 0)
        pthread_detach(thread);
    pthread_sigmask(SIG_SETMASK, &original, NULL);
}
