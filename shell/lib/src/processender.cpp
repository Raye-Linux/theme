// SPDX-License-Identifier: GPL-3.0-or-later

#include "processender.h"

#include <QTimer>

#include <csignal>
#include <sys/syscall.h>
#include <unistd.h>

static int handleOf(qint64 pid)
{
    return int(::syscall(SYS_pidfd_open, pid_t(pid), 0));
}

static bool send(int fd, int signal)
{
    return ::syscall(SYS_pidfd_send_signal, fd, signal, nullptr, 0) == 0;
}

ProcessEnder::ProcessEnder(std::chrono::milliseconds grace, QObject *parent)
    : QObject(parent)
    , m_grace(grace)
{
}

ProcessEnder::~ProcessEnder()
{
    for (int fd : std::as_const(m_asked))
        ::close(fd);
}

void ProcessEnder::forget(qint64 pid, int fd)
{
    if (m_asked.value(pid, -1) != fd)
        return;
    m_asked.remove(pid);
    ::close(fd);
}

bool ProcessEnder::end(qint64 pid)
{
    if (pid <= 1)
        return false;
    if (const int asked = m_asked.value(pid, -1); asked >= 0) {
        const bool stopped = send(asked, SIGKILL);
        forget(pid, asked);
        if (stopped)
            return true;
    }
    const int fd = handleOf(pid);
    if (fd < 0)
        return false;
    if (!send(fd, SIGTERM)) {
        ::close(fd);
        return false;
    }
    m_asked.insert(pid, fd);
    QTimer::singleShot(m_grace, this, [this, pid, fd] {
        if (m_asked.value(pid, -1) != fd)
            return;
        send(fd, SIGKILL);
        forget(pid, fd);
    });
    return true;
}
