// SPDX-License-Identifier: GPL-3.0-or-later
#include "iconcontrast.h"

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
}

bool IconContrast::lost(const QVariant &icon, const QColor &from, const QColor &to)
{
    const QIcon picture = icon.canConvert<QIcon>() ? icon.value<QIcon>() : QIcon::fromTheme(icon.toString());
    const QImage image = picture.pixmap(QSize(sampleSize, sampleSize), 1.0).toImage();
    const double first = luminance(from);
    const double last = luminance(to);
    int drawn = 0;
    int seen = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor color = image.pixelColor(x, y);
            if (color.alpha() < 128)
                continue;
            const double own = luminance(color);
            ++drawn;
            seen += std::min(contrast(own, first), contrast(own, last)) >= enoughContrast;
        }
    }
    return drawn > 0 && seen < drawn * enoughPixels;
}
