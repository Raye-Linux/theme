// SPDX-License-Identifier: GPL-3.0-or-later

#include "applist.h"

#include <KServiceGroup>
#include <KSycoca>

#include <QLoggingCategory>
#include <QProcess>
#include <QProcessEnvironment>

using namespace Qt::StringLiterals;

Q_LOGGING_CATEGORY(lcAppList, "raye.shell.applist", QtInfoMsg)

AppList::AppList(QObject *parent)
    : QObject(parent)
{
}

bool AppList::isEmpty()
{
    const KServiceGroup::Ptr root = KServiceGroup::root();
    return !root || !root->isValid() || root->entries().isEmpty();
}

bool AppList::rebuildIfEmpty()
{
    if (m_tried || !isEmpty())
        return false;
    m_tried = true;
    qCInfo(lcAppList) << "no apps in the list, making it again";
    auto *process = new QProcess(this);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(u"XDG_MENU_PREFIX"_s, u"raye-"_s);
    process->setProcessEnvironment(env);
    process->setStandardOutputFile(QProcess::nullDevice());
    process->setStandardErrorFile(QProcess::nullDevice());
    connect(process, &QProcess::errorOccurred, this, [process](QProcess::ProcessError error) {
        qCWarning(lcAppList) << "kbuildsycoca6:" << process->errorString();
        if (error == QProcess::FailedToStart)
            process->deleteLater();
    });
    connect(process, &QProcess::finished, this, [this, process] {
        process->deleteLater();
        // the models of Start and the taskbar follow KSycoca's own signal
        KSycoca::self()->ensureCacheValid();
        Q_EMIT rebuilt();
    });
    process->start(u"kbuildsycoca6"_s, {u"--noincremental"_s});
    return true;
}
