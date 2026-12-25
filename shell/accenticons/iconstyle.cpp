/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "iconstyle.h"

#include "distance.h"
#include "onecolor.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace Raye::Icons
{
namespace
{
float smooth(float x, float a, float b)
{
    const float t = std::clamp((x - a) / (b - a), 0.0F, 1.0F);
    return t * t * (3 - 2 * t);
}

//* sets the holes of a shape too: the line goes round the outside alone
void fillHoles(std::vector<char> &in, int w, int h)
{
    std::vector<char> outside(in.size(), 0);
    std::vector<int> open;
    const auto visit = [&](int x, int y) {
        const int i = y * w + x;
        if (!in[i] && !outside[i]) {
            outside[i] = 1;
            open.push_back(i);
        }
    };
    for (int x = 0; x < w; ++x) {
        visit(x, 0);
        visit(x, h - 1);
    }
    for (int y = 0; y < h; ++y) {
        visit(0, y);
        visit(w - 1, y);
    }
    while (!open.empty()) {
        const int i = open.back(), x = i % w, y = i / w;
        open.pop_back();
        visit(std::max(x - 1, 0), y);
        visit(std::min(x + 1, w - 1), y);
        visit(x, std::max(y - 1, 0));
        visit(x, std::min(y + 1, h - 1));
    }
    for (size_t i = 0; i < in.size(); ++i)
        in[i] = !outside[i];
}
}

int gridFor(int size)
{
    return std::clamp(4 * size, 128, 256);
}

QString Style::name() const
{
    return QStringLiteral("%1-%2-%3").arg(int(colors)).arg(int(outline)).arg(int(line));
}

QColor lineColor(Style::Line line, const QColor &accent, bool night)
{
    const QColor black(0x10, 0x0F, 0x14);
    switch (line) {
    case Style::Line::Accent:
        return paintFor(accent, night).line;
    case Style::Line::White:
        return Qt::white;
    case Style::Line::Black:
        return black;
    case Style::Line::Automatic:
        break;
    }
    return night ? QColor(Qt::white) : black;
}

QImage darkened(const QImage &image)
{
    QImage out = image.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < out.height(); ++y) {
        auto *row = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < out.width(); ++x) {
            const float r = float(qRed(row[x])) / 255, g = float(qGreen(row[x])) / 255, b = float(qBlue(row[x])) / 255;
            const float colourful = std::max({r, g, b}) - std::min({r, g, b});
            const float k = 255 * (0.90F - 0.32F * smooth(colourful, 0.08F, 0.40F));
            // a yellow that is only made darker turns olive: it goes to orange
            const float warm = smooth(std::min(r, g) - b, 0.05F, 0.60F);
            const auto part = [](float v) { return std::clamp(int(std::lround(v)), 0, 255); };
            row[x] = qRgba(part(r * k * (1 + 0.12F * warm)), part(g * k * (1 - 0.20F * warm)), part(b * k), qAlpha(row[x]));
        }
    }
    return out;
}

QImage outlined(const QImage &source, int size, bool thick, const QColor &color)
{
    const int grid = gridFor(size);
    const QImage image = source.convertToFormat(QImage::Format_ARGB32_Premultiplied).scaled(grid, grid, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    const int w = image.width(), h = image.height();
    // a shadow is not the shape of the icon
    constexpr int Solid = 127;
    int first = w, last = -1, upper = h, lower = -1;
    for (int y = 0; y < h; ++y) {
        const auto *row = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < w; ++x) {
            if (qAlpha(row[x]) > Solid) {
                first = std::min(first, x);
                last = std::max(last, x);
                upper = std::min(upper, y);
                lower = y;
            }
        }
    }
    if (last < 0)
        return {};
    const QRect box(QPoint(first, upper), QPoint(last, lower));
    const float width = std::max(1.0F, float(size) / 32) * (thick ? 2 : 1);
    constexpr float Air = 0.25F; // between the line and the edge of the picture
    // pixels of the finished icon in one step of the grid
    const float scale = std::min(float(size) / grid, (float(size) - 2 * (width + Air)) / float(std::max(box.width(), box.height())));
    const float stroke = width / scale;
    const int side = int(std::lround(float(size) / scale));
    const int left = (side - box.width()) / 2 - box.x(), top = (side - box.height()) / 2 - box.y();
    std::vector<char> in(size_t(side) * side, 0);
    std::vector<QRgb> icon(in.size(), 0);
    for (int y = std::max(0, -top); y < std::min(h, side - top); ++y) {
        const auto *row = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = std::max(0, -left); x < std::min(w, side - left); ++x) {
            const size_t i = size_t(y + top) * side + x + left;
            icon[i] = row[x];
            in[i] = qAlpha(row[x]) > Solid;
        }
    }
    fillHoles(in, side, side);
    std::vector<char> around(in.size());
    std::transform(in.cbegin(), in.cend(), around.begin(), [](char c) { return char(!c); });
    const std::vector<float> outside = distanceTo(in, side, side), inside = distanceTo(around, side, side);
    QImage out(side, side, QImage::Format_ARGB32_Premultiplied);
    const float lr = float(color.redF()), lg = float(color.greenF()), lb = float(color.blueF());
    for (int y = 0; y < side; ++y) {
        auto *row = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < side; ++x) {
            const size_t i = size_t(y) * side + x;
            const float d = in[i] ? inside[i] - 0.5F : 0.5F - outside[i]; // above 0 in the icon
            // under the soft edge of the icon, not under its glass
            const float line = std::clamp(d + stroke + 0.5F, 0.0F, 1.0F) * std::clamp(2.5F - d, 0.0F, 1.0F);
            // the shadow goes, the line takes its place
            const QRgb own = d > -1.5F ? icon[i] : 0;
            const float under = line * (1 - float(qAlpha(own)) / 255);
            const auto mix = [under](int a, float b) { return std::min(255, int(std::lround(float(a) + 255 * b * under))); };
            row[x] = qRgba(mix(qRed(own), lr), mix(qGreen(own), lg), mix(qBlue(own), lb), mix(qAlpha(own), 1));
        }
    }
    return out.scaled(2 * size, 2 * size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}
}
