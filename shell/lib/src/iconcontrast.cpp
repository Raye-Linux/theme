// SPDX-License-Identifier: GPL-3.0-or-later
#include "iconcontrast.h"

#include <QDBusConnection>
#include <QImage>
#include <QPixmap>

#include <algorithm>
#include <cmath>

namespace {

constexpr int sampleSize = 32;
// a pixel stands out from this contrast on (WCAG), and an icon is seen when
// this share of it does: the white sign of the terminal is a twentieth
constexpr double enoughContrast = 2.0;
constexpr double enoughPixels = 0.04;
// an icon that covers less than this is a drawing in lines, not a tile: dark
// lines on the colour of the bar are hard to see long before they are lost
constexpr double fullPicture = 0.55;
constexpr int settleTime = 400; // ms

double linear(double value)
{
    return value <= 0.03928 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
}

double luminance(const QColor &color)
{
    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) + 0.0722 * linear(color.blueF());
}

double contrast(double a, double b)
{
    return (std::max(a, b) + 0.05) / (std::min(a, b) + 0.05);
}

} // namespace

IconContrast::IconContrast(QObject *parent)
    : QObject(parent)
{
    // it is told once for each kind of icon, and Qt has to forget the old ones
    m_settled.setSingleShot(true);
    m_settled.setInterval(settleTime);
    connect(&m_settled, &QTimer::timeout, this, [this] {
        ++m_revision;
        Q_EMIT revisionChanged();
    });
    QDBusConnection::sessionBus().connect(QString(), QStringLiteral("/KIconLoader"), QStringLiteral("org.kde.KIconLoader"), QStringLiteral("iconChanged"), this,
                                          SLOT(iconsChanged()));
}

void IconContrast::iconsChanged()
{
    m_settled.start();
}

bool IconContrast::lost(const QVariant &icon, const QColor &from, const QColor &to)
{
    const QIcon picture = icon.canConvert<QIcon>() ? icon.value<QIcon>() : QIcon::fromTheme(icon.toString());
    const QImage image = picture.pixmap(QSize(sampleSize, sampleSize), 1.0).toImage();
    const double first = luminance(from);
    const double last = luminance(to);
    int drawn = 0;
    int seen = 0;
    int lighter = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor color = image.pixelColor(x, y);
            if (color.alpha() < 128)
                continue;
            const double own = luminance(color);
            ++drawn;
            const bool stands = std::min(contrast(own, first), contrast(own, last)) >= enoughContrast;
            seen += stands;
            lighter += stands && own > std::max(first, last);
        }
    }
    const bool lines = drawn < image.width() * image.height() * fullPicture;
    return drawn > 0 && (lines ? lighter : seen) < drawn * enoughPixels;
}
