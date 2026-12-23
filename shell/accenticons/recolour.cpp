/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "recolour.h"

#include <QRegularExpression>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace Raye::Icons
{
namespace
{
// OKLCH: lightness, colourfulness and hue as the eye sees them
struct Lch {
    double l;
    double c;
    double h;
};

double toLinear(double v)
{
    return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
}

double fromLinear(double v)
{
    return v <= 0.0031308 ? v * 12.92 : 1.055 * std::pow(v, 1 / 2.4) - 0.055;
}

Lch toLch(const QColor &color)
{
    const double r = toLinear(color.redF());
    const double g = toLinear(color.greenF());
    const double b = toLinear(color.blueF());
    const double l = std::cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b);
    const double m = std::cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b);
    const double s = std::cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
    const double a = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s;
    const double bb = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s;
    double hue = std::atan2(bb, a) * 180 / std::numbers::pi;
    if (hue < 0) {
        hue += 360;
    }
    return {0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s, std::hypot(a, bb), hue};
}

bool toRgb(const Lch &lch, double alpha, QColor *out)
{
    const double a = lch.c * std::cos(lch.h * std::numbers::pi / 180);
    const double b = lch.c * std::sin(lch.h * std::numbers::pi / 180);
    const double l = std::pow(lch.l + 0.3963377774 * a + 0.2158037573 * b, 3);
    const double m = std::pow(lch.l - 0.1055613458 * a - 0.0638541728 * b, 3);
    const double s = std::pow(lch.l - 0.0894841775 * a - 1.2914855480 * b, 3);
    const double rgb[3] = {4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s,
                           -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s,
                           -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s};
    constexpr double Slack = 0.0005;
    bool fits = true;
    float v[3];
    for (int i = 0; i < 3; ++i) {
        fits = fits && rgb[i] >= -Slack && rgb[i] <= 1 + Slack;
        v[i] = float(std::clamp(fromLinear(std::clamp(rgb[i], 0.0, 1.0)), 0.0, 1.0));
    }
    *out = QColor::fromRgbF(v[0], v[1], v[2], float(alpha));
    return fits;
}

// the violets the icons are drawn in, and the blues and pinks their
// gradients run to
constexpr double VioletFrom = 283;
constexpr double VioletTo = 322;
constexpr double FamilyFrom = 262;
constexpr double FamilyTo = 352;
constexpr double LeastChroma = 0.02;
constexpr double VioletChroma = 0.12;
// a gradient that ran from blue to pink stays one colour with a nuance
constexpr double HueSpread = 0.45;
constexpr double LightnessMin = 0.46;
constexpr double LightnessMax = 0.72;

bool isViolet(const Lch &lch)
{
    return lch.c >= VioletChroma && lch.h >= VioletFrom && lch.h <= VioletTo;
}

const QRegularExpression &hexColour()
{
    static const QRegularExpression rx(QStringLiteral("(?<!url\\()(?<!href=\")#([0-9A-Fa-f]{6}|[0-9A-Fa-f]{3})(?![0-9A-Za-z_-])"));
    return rx;
}
}

Recolour::Recolour(const QColor &accent)
{
    const Lch from = toLch(shippedAccent);
    const Lch to = toLch(accent);
    m_lightness = std::clamp(to.l, LightnessMin, LightnessMax) - from.l;
    m_chroma = std::min(1.0, to.c / from.c);
    m_hue = to.h;
}

QColor Recolour::shade(const QColor &color) const
{
    Lch lch = toLch(color);
    if (lch.c < LeastChroma || lch.h < FamilyFrom || lch.h > FamilyTo) {
        return color;
    }
    static const double shippedHue = toLch(shippedAccent).h;
    lch.h = m_hue + (lch.h - shippedHue) * HueSpread;
    lch.c *= m_chroma;
    // whites and near blacks stay where they are, the middle moves most
    lch.l = std::clamp(lch.l + m_lightness * std::clamp(4 * lch.l * (1 - lch.l), 0.0, 1.0), 0.0, 1.0);
    QColor out;
    // less colourful until the screen can show it, rather than another hue
    while (!toRgb(lch, color.alphaF(), &out)) {
        lch.c *= 0.96;
    }
    return out;
}

QByteArray Recolour::svg(const QByteArray &source) const
{
    const QString text = QString::fromUtf8(source);
    bool violet = false;
    QString out;
    out.reserve(text.size());
    qsizetype done = 0;
    for (auto it = hexColour().globalMatch(text); it.hasNext();) {
        const QRegularExpressionMatch match = it.next();
        const QColor color(match.captured());
        violet = violet || isViolet(toLch(color));
        out += QStringView(text).mid(done, match.capturedStart() - done);
        const QColor shaded = shade(color);
        out += shaded == color ? match.captured() : shaded.name(QColor::HexRgb);
        done = match.capturedEnd();
    }
    if (!violet) {
        return {};
    }
    out += QStringView(text).mid(done);
    return out.toUtf8();
}

QImage Recolour::image(const QImage &source) const
{
    QImage out = source.convertToFormat(QImage::Format_ARGB32);
    bool violet = false;
    QRgb last = 0;
    QRgb lastShade = 0;
    for (int y = 0; y < out.height(); ++y) {
        auto *line = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < out.width(); ++x) {
            if (qAlpha(line[x]) == 0) {
                continue;
            }
            if (line[x] != last) {
                last = line[x];
                const QColor color = QColor::fromRgba(last);
                violet = violet || isViolet(toLch(color));
                lastShade = shade(color).rgba();
            }
            line[x] = lastShade;
        }
    }
    return violet ? out : QImage();
}
}
