#include "card.h"
#include "news.h"

#include <KIO/CommandLauncherJob>

Card::Card(const Choices &choices, QObject *parent)
    : QObject(parent)
    , m_choices(choices)
{
}

QString Card::version() const
{
    return News::version();
}

QVariantList Card::points() const
{
    QVariantList list;
    const QList<NewsPoint> points = News::points();
    for (const NewsPoint &point : points)
        list << QVariantMap{{QStringLiteral("title"), point.title.toString()}, {QStringLiteral("text"), point.text.toString()}};
    return list;
}

void Card::show(int point)
{
    Q_EMIT toured();
    const NewsPoint wanted = News::points().value(point);
    if (wanted.program.isEmpty())
        return;
    auto *job = new KIO::CommandLauncherJob(wanted.program, wanted.arguments, this);
    connect(job, &KJob::result, this, [this, job] {
        if (job->error())
            Q_EMIT openFailed();
    });
    job->start();
}

bool Card::never()
{
    return m_choices.setNever();
}
