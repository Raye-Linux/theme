// Ends a process: asked first (SIGTERM), so that it can save and clean up,
// and stopped (SIGKILL) when it is still there after a few seconds or when
// it is asked for a second time.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QHash>
#include <QObject>

#include <chrono>

class ProcessEnder : public QObject
{
    Q_OBJECT

public:
    explicit ProcessEnder(std::chrono::milliseconds grace, QObject *parent = nullptr);
    ~ProcessEnder() override;

    // false: there is no such process, or it is not ours to end
    bool end(qint64 pid);

private:
    void forget(qint64 pid, int fd);

    std::chrono::milliseconds m_grace;
    // the ones asked: a handle is the process itself, never a later one
    // that was given the same number
    QHash<qint64, int> m_asked;
};
