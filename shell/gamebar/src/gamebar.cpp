// SPDX-License-Identifier: GPL-3.0-or-later
#include "gamebar.h"

#include "barstate.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDebug>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>

namespace
{
constexpr int s_refreshMs = 500;
const QString s_recorder = QStringLiteral("org.kde.Spectacle");

QString recorderProgram()
{
    return QStandardPaths::findExecutable(QStringLiteral("spectacle"));
}
}

GameBar::GameBar(QObject *parent)
    : QObject(parent)
{
    connect(&m_timer, &QTimer::timeout, this, &GameBar::refresh);
    m_timer.start(s_refreshMs);
    refresh();
}

void GameBar::refresh()
{
    m_reading = GameStats::readSensors();
    // the file Settings > Gaming writes
    const QString config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    m_counter = BarState::counter(QFile::exists(config + QStringLiteral("/environment.d/90-raye-mangohud.conf")),
                                  qEnvironmentVariable("MANGOHUD") == QLatin1String("1"));
    askRecorder();
    Q_EMIT changed();
}

void GameBar::askRecorder()
{
    auto *bus = QDBusConnection::sessionBus().interface();
    const qint64 pid = bus ? bus->servicePid(s_recorder).value() : 0;
    if (pid == 0) {
        m_recording = false;
        return;
    }
    auto message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.StatusNotifierWatcher"), QStringLiteral("/StatusNotifierWatcher"),
                                                  QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Get"));
    message << QStringLiteral("org.kde.StatusNotifierWatcher") << QStringLiteral("RegisteredStatusNotifierItems");
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, bus, pid] {
        const QDBusPendingReply<QDBusVariant> reply = *watcher;
        watcher->deleteLater();
        if (reply.isError())
            return;
        const bool now = BarState::records(reply.value().variant().toStringList(), pid,
                                           [bus](const QString &service) { return qint64(bus->servicePid(service).value()); });
        if (now != m_recording) {
            m_recording = now;
            Q_EMIT changed();
        }
    });
}

bool GameBar::recorderInstalled() const
{
    return !recorderProgram().isEmpty();
}

void GameBar::screenshot()
{
    // while it records, any other order to the recorder ends the recording
    if (m_recording)
        return;
    if (!QProcess::startDetached(recorderProgram(), {QStringLiteral("--current"), QStringLiteral("--background")}))
        qWarning() << "raye-gamebar: the screenshot tool did not start";
}

void GameBar::toggleRecording()
{
    // the same order starts and ends it
    if (!QProcess::startDetached(recorderProgram(), {QStringLiteral("--record"), QStringLiteral("screen")}))
        qWarning() << "raye-gamebar: the recorder did not start";
}

void GameBar::activate()
{
    Q_EMIT closeRequested();
}

void GameBar::quit()
{
    m_timer.stop();
    QCoreApplication::quit();
}
