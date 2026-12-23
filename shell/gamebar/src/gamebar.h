// The game bar's link to the sensors and Raye's recorder. It
// lives as long as the bar is open.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "gamestats.h"

#include <QObject>
#include <QTimer>

class GameBar : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.raye.GameBar")
    // below zero while unknown
    Q_PROPERTY(int cpuTemp READ cpuTemp NOTIFY changed)
    Q_PROPERTY(int gpuTemp READ gpuTemp NOTIFY changed)
    // see BarState::counter
    Q_PROPERTY(QString counter READ counter NOTIFY changed)
    Q_PROPERTY(bool recorderInstalled READ recorderInstalled CONSTANT)
    Q_PROPERTY(bool recording READ recording NOTIFY changed)

public:
    explicit GameBar(QObject *parent = nullptr);

    int cpuTemp() const { return m_reading.cpuTemp; }
    int gpuTemp() const { return m_reading.gpuTemp; }
    QString counter() const { return m_counter; }
    bool recorderInstalled() const;
    bool recording() const { return m_recording; }

    // both are called once the bar is off the screen
    Q_INVOKABLE void screenshot();
    Q_INVOKABLE void toggleRecording();
    Q_INVOKABLE void quit();

public Q_SLOTS:
    // Win+G again
    Q_SCRIPTABLE void activate();

Q_SIGNALS:
    void changed();
    void closeRequested();

private:
    void refresh();
    void askRecorder();

    GameStats::Reading m_reading;
    QTimer m_timer;
    QString m_counter;
    bool m_recording = false;
};
