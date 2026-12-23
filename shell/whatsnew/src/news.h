// The points of the card: at most three, each one something a person can see.
#pragma once

#include <KLocalizedString>

#include <QList>
#include <QString>
#include <QStringList>

struct NewsPoint {
    KLocalizedString title;
    KLocalizedString text;
    // what "Show me" opens; empty when the text already says where to click
    QString program;
    QStringList arguments;
};

namespace News
{
constexpr int MaxPoints = 3;
QString version();
QList<NewsPoint> points();
}
