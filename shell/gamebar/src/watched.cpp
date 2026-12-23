// SPDX-License-Identifier: GPL-3.0-or-later
#include "watched.h"

#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <sys/wait.h>
#include <unistd.h>

int runWatched(const std::function<int()> &run, const std::function<void()> &afterCrash)
{
    const pid_t bar = ::fork();
    if (bar < 0)
        return run(); // no second process to be had: a bar without a watcher
    if (bar == 0)
        std::exit(run());

    for (const int ending : {SIGTERM, SIGINT, SIGHUP})
        std::signal(ending, SIG_IGN);
    int status = 0;
    while (::waitpid(bar, &status, 0) < 0) {
        if (errno != EINTR)
            return 1;
    }
    if (WIFEXITED(status))
        return WEXITSTATUS(status);
    afterCrash();
    return 1;
}
