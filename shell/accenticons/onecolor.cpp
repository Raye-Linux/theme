/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "onecolor.h"

#include <QBuffer>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QPoint>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace Raye::Icons
{
namespace
{
constexpr int Grid = 256; // the longer side of an icon while it is worked out
constexpr int Room = 56; // around it, enough for the line and the margin of the smallest size
constexpr int SmallestSource = 32;
constexpr int LargestFile = 8 * 1024 * 1024;
constexpr int MostApps = 600;
// the logo of the Start button, which has a setting of its own
const QString logo = QStringLiteral("raye-eye");

float smooth(float x, float a, float b)
{
    const float t = std::clamp((x - a) / std::max(b - a, 1e-6F), 0.0F, 1.0F);
    return t * t * (3 - 2 * t);
}

//* the distance of each pixel to the nearest one that is set (Felzenszwalb's way)
std::vector<float> distanceTo(const std::vector<char> &set, int w, int h)
{
    constexpr float far = 1e9F;
    std::vector<float> grid(set.size());
    for (size_t i = 0; i < set.size(); ++i)
        grid[i] = set[i] ? 0 : far;
    std::vector<int> v(size_t(std::max(w, h)));
    std::vector<float> z(v.size() + 1), out(v.size());
    const auto pass = [&v, &z, &out](std::vector<float> &f) {
        const int n = int(f.size());
        int k = 0;
        z[0] = -std::numeric_limits<float>::infinity();
        z[1] = std::numeric_limits<float>::infinity();
        for (int q = 1; q < n; ++q) {
            const auto meet = [&](int p) { return ((f[q] + float(q) * q) - (f[p] + float(p) * p)) / (2.0F * (q - p)); };
            float s = meet(v[k]);
            while (s <= z[k])
                s = meet(v[--k]);
            v[++k] = q;
            z[k] = s;
            z[k + 1] = std::numeric_limits<float>::infinity();
        }
        for (int q = 0, i = 0; q < n; ++q) {
            while (z[i + 1] < q)
                ++i;
            out[q] = float(q - v[i]) * (q - v[i]) + f[v[i]];
        }
        std::copy_n(out.begin(), n, f.begin());
    };
    std::vector<float> line(h);
    for (int x = 0; x < w; ++x) {
        for (int y = 0; y < h; ++y)
            line[y] = grid[size_t(y) * w + x];
        pass(line);
        for (int y = 0; y < h; ++y)
            grid[size_t(y) * w + x] = line[y];
    }
    line.resize(w);
    for (int y = 0; y < h; ++y) {
        std::copy_n(grid.begin() + qsizetype(y) * w, w, line.begin());
        pass(line);
        std::copy_n(line.begin(), w, grid.begin() + qsizetype(y) * w);
    }
    for (float &d : grid)
        d = std::sqrt(d);
    return grid;
}

//* how much of its convex hull a shape fills: a tile or a disc fills it all
double solidity(const std::vector<char> &in, int w, int h)
{
    std::vector<QPoint> points;
    double area = 0;
    for (int y = 0; y < h; ++y) {
        int first = -1, last = -1;
        for (int x = 0; x < w; ++x) {
            if (in[size_t(y) * w + x]) {
                first = first < 0 ? x : first;
                last = x;
                ++area;
            }
        }
        if (first >= 0)
            points.insert(points.end(), {QPoint(first, y), QPoint(last + 1, y), QPoint(first, y + 1), QPoint(last + 1, y + 1)});
    }
    const auto less = [](QPoint a, QPoint b) { return a.x() != b.x() ? a.x() < b.x() : a.y() < b.y(); };
    std::sort(points.begin(), points.end(), less);
    std::vector<QPoint> hull;
    const auto half = [&hull](auto from, auto to) {
        const size_t start = hull.size();
        for (auto it = from; it != to; ++it) {
            while (hull.size() > start + 1) {
                const QPoint a = hull[hull.size() - 2], b = hull.back();
                if (qint64(b.x() - a.x()) * (it->y() - a.y()) - qint64(b.y() - a.y()) * (it->x() - a.x()) > 0)
                    break;
                hull.pop_back();
            }
            hull.push_back(*it);
        }
        hull.pop_back();
    };
    half(points.cbegin(), points.cend());
    half(points.crbegin(), points.crend());
    double twice = 0;
    for (size_t i = 0; i < hull.size(); ++i) {
        const QPoint a = hull[i], b = hull[(i + 1) % hull.size()];
        twice += double(a.x()) * b.y() - double(b.x()) * a.y();
    }
    return twice == 0 ? 0 : area / (std::abs(twice) / 2);
}

float percentile(std::vector<float> values, double part)
{
    if (values.empty())
        return 0;
    const auto at = values.begin() + qsizetype(part * double(values.size() - 1));
    std::nth_element(values.begin(), at, values.end());
    return *at;
}

//* colour = a + b x + c y, the least squares way; false when it has no answer
bool fitPlane(const std::vector<std::array<float, 5>> &samples, std::array<std::array<double, 3>, 3> &plane)
{
    double m[3][6] = {};
    for (const auto &s : samples) {
        const double at[3] = {1, s[0], s[1]};
        for (int r = 0; r < 3; ++r) {
            for (int c = 0; c < 3; ++c) {
                m[r][c] += at[r] * at[c];
                m[r][3 + c] += at[r] * s[2 + c];
            }
        }
    }
    for (int i = 0; i < 3; ++i) {
        int best = i;
        for (int r = i + 1; r < 3; ++r)
            best = std::abs(m[r][i]) > std::abs(m[best][i]) ? r : best;
        if (std::abs(m[best][i]) < 1e-9)
            return false;
        std::swap_ranges(m[i], m[i] + 6, m[best]);
        for (int r = 0; r < 3; ++r) {
            const double k = r == i ? 0 : m[r][i] / m[i][i];
            for (int c = 0; c < 6; ++c)
                m[r][c] -= k * m[i][c];
        }
    }
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c)
            plane[r][c] = m[r][3 + c] / m[r][r];
    }
    return true;
}
}

Paint paintFor(const QColor &accent, bool night)
{
    constexpr double Contrast = 2.6;
    const auto luminance = [](const QColor &c) {
        const auto linear = [](double v) { return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * linear(c.redF()) + 0.7152 * linear(c.greenF()) + 0.0722 * linear(c.blueF());
    };
    const double ground = luminance(night ? QColor(0x1B, 0x1A, 0x20) : QColor(0xF3, 0xF2, 0xF6));
    float h = 0, s = 0, l = 0;
    accent.toHsl().getHslF(&h, &s, &l);
    QColor line = accent;
    for (int step = 0; step < 50; ++step) {
        const double own = luminance(line);
        if ((std::max(own, ground) + 0.05) / (std::min(own, ground) + 0.05) >= Contrast)
            break;
        l = std::clamp(l + (night ? 0.02F : -0.02F), 0.0F, 1.0F);
        line = QColor::fromHslF(std::max(h, 0.0F), s, l).toRgb();
    }
    return {line, night ? QColor(Qt::white) : QColor(0x16, 0x14, 0x1C)};
}

OneColor::OneColor(const QImage &source)
{
    if (source.width() < SmallestSource || source.height() < SmallestSource)
        return;
    const QImage full = source.convertToFormat(QImage::Format_ARGB32);
    QRect box;
    for (int y = 0; y < full.height(); ++y) {
        const auto *row = reinterpret_cast<const QRgb *>(full.constScanLine(y));
        for (int x = 0; x < full.width(); ++x) {
            if (qAlpha(row[x]) > 40)
                box |= QRect(x, y, 1, 1);
        }
    }
    if (box.width() < 8 || box.height() < 8)
        return;
    const QImage image = full.copy(box)
                             .convertToFormat(QImage::Format_ARGB32_Premultiplied)
                             .scaled(Grid, Grid, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                             .convertToFormat(QImage::Format_ARGB32);
    const int w = m_width = image.width(), h = m_height = image.height();
    const size_t n = size_t(w) * h;
    m_shape.resize(n);
    m_tone.assign(n, 0);
    std::vector<char> in(n);
    std::vector<std::array<float, 3>> rgb(n);
    std::vector<float> light;
    for (int y = 0; y < h; ++y) {
        const auto *row = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * w + x;
            rgb[i] = {float(qRed(row[x])), float(qGreen(row[x])), float(qBlue(row[x]))};
            m_shape[i] = float(qAlpha(row[x])) / 255;
            in[i] = m_shape[i] > 0.5F;
        }
    }
    const auto lightness = [&rgb](size_t i) { return (0.30F * rgb[i][0] + 0.59F * rgb[i][1] + 0.11F * rgb[i][2]) / 255; };
    for (size_t i = 0; i < n; ++i) {
        if (in[i])
            light.push_back(lightness(i));
    }
    if (light.size() < n / 20)
        return;

    // the picture ends where it is cut off: that is an edge too
    const int pw = w + 2 * Room, ph = h + 2 * Room;
    std::vector<char> filled(size_t(pw) * ph, 0), around(size_t(pw) * ph, 1);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y + Room) * pw + x + Room;
            filled[i] = in[size_t(y) * w + x];
            around[i] = !filled[i];
        }
    }
    m_depth = distanceTo(around, pw, ph);
    const std::vector<float> away = distanceTo(filled, pw, ph);
    for (size_t i = 0; i < m_depth.size(); ++i)
        m_depth[i] = filled[i] ? m_depth[i] - 0.5F : 0.5F - away[i];
    const auto depth = [&](int x, int y) { return m_depth[size_t(y + Room) * pw + x + Room] + 0.5F; };

    // one even colour (or an even gradient) just inside the edge is a tile
    std::vector<std::array<float, 5>> band;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const float d = depth(x, y);
            const size_t i = size_t(y) * w + x;
            if (in[i] && d > 5 && d <= 12)
                band.push_back({float(x) / Grid - 0.5F, float(y) / Grid - 0.5F, rgb[i][0], rgb[i][1], rgb[i][2]});
        }
    }
    const double solid = solidity(in, w, h);
    std::array<std::array<double, 3>, 3> plane{};
    const auto off = [&plane](float x, float y, const float *c) {
        double sum = 0;
        for (int k = 0; k < 3; ++k) {
            const double d = plane[0][k] + plane[1][k] * x + plane[2][k] * y - c[k];
            sum += d * d;
        }
        return float(std::sqrt(sum));
    };
    std::vector<std::array<float, 5>> keep = band;
    bool even = band.size() > 200;
    for (int round = 0; round < 4 && even; ++round) {
        even = fitPlane(keep, plane);
        keep.clear();
        for (const auto &s : band) {
            if (off(s[0], s[1], &s[2]) < 48)
                keep.push_back(s);
        }
        even = even && double(keep.size()) > 0.72 * double(band.size());
    }
    if (even && solid > 0.95) {
        std::vector<float> far(n), inner;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const size_t i = size_t(y) * w + x;
                far[i] = off(float(x) / Grid - 0.5F, float(y) / Grid - 0.5F, rgb[i].data());
                if (depth(x, y) > 6)
                    inner.push_back(far[i]);
            }
        }
        const float top = std::max(percentile(inner, 0.97), 60.0F);
        size_t inked = 0;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const size_t i = size_t(y) * w + x;
                // the shine along a tile's edge is not its sign
                m_tone[i] = depth(x, y) > 6 ? smooth(far[i], 0.16F * top, 0.62F * top) * m_shape[i] : 0;
                inked += m_tone[i] > 0.5F;
            }
        }
        const double part = double(inked) / double(std::max<size_t>(inner.size(), 1));
        // a face that fills the tile reads better in grays (a clock)
        m_tile = part > 0.02 && part < 0.6;
    }
    if (m_tile) {
        m_usable = true;
        return;
    }
    const float low = percentile(light, 0.04), high = percentile(light, 0.96);
    // a full tile or disc of one shade says nothing without its colour
    if (high - low < 0.12F && solid > 0.9)
        return;
    m_plain = high - low < 0.12F;
    for (size_t i = 0; i < n; ++i)
        m_tone[i] = m_plain ? 1 : std::clamp((lightness(i) - low) / (high - low), 0.0F, 1.0F);
    m_usable = true;
}

QList<QImage> OneColor::draw(int size, const QList<Paint> &paints) const
{
    if (!m_usable)
        return {};
    const float line = size <= 16 ? 1.25F : size <= 24 ? 1.5F : size <= 32 ? 1.75F : 0.047F * float(size);
    const float margin = size <= 24 ? 1 : size <= 32 ? 1.5F : float(size) / 24;
    // pixels of the finished icon to steps of the grid
    const float room = float(size) - 2 * margin - (m_tile ? 0 : 2 * line);
    const float step = float(Grid) / room;
    const float stroke = line * step;
    const int border = std::min(int(std::ceil((margin + (m_tile ? 0 : line)) * step)), Room);
    const int side = Grid + 2 * border;
    const int left = (side - m_width) / 2, top = (side - m_height) / 2;
    QList<QImage> images;
    for (qsizetype k = 0; k < paints.size(); ++k)
        images << QImage(side, side, QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < side; ++y) {
        std::vector<QRgb *> rows;
        for (QImage &image : images)
            rows.push_back(reinterpret_cast<QRgb *>(image.scanLine(y)));
        for (int x = 0; x < side; ++x) {
            const int sx = x - left, sy = y - top;
            // the shorter side has more room than was measured: empty
            const bool measured = sx >= -Room && sy >= -Room && sx < m_width + Room && sy < m_height + Room;
            const float d = measured ? m_depth[size_t(sy + Room) * size_t(m_width + 2 * Room) + size_t(sx + Room)] : -float(Grid);
            float edge = 0, tone = 0, whole = 0;
            if (m_tile) {
                edge = std::clamp(d + 0.5F, 0.0F, 1.0F) * std::clamp(stroke - d + 0.5F, 0.0F, 1.0F);
            } else {
                edge = std::clamp(d + stroke + 0.5F, 0.0F, 1.0F) * std::clamp(0.5F - d, 0.0F, 1.0F);
            }
            if (sx >= 0 && sy >= 0 && sx < m_width && sy < m_height) {
                const size_t s = size_t(sy) * m_width + sx;
                tone = m_tone[s];
                whole = m_tile ? 1 : std::clamp(d + 0.5F, 0.0F, 1.0F);
            }
            if (edge <= 0 && tone * whole <= 0 && d < 0) {
                for (QRgb *row : rows)
                    row[x] = 0;
                continue;
            }
            for (qsizetype k = 0; k < paints.size(); ++k) {
                const auto &[accent, ink] = paints.at(k);
                // light parts take the most of a white ink, dark parts of a dark one
                const float t = m_tile || m_plain ? tone : 0.30F + 0.70F * (ink.lightnessF() > 0.5F ? tone : 1 - tone);
                const float under = t * whole * (1 - edge);
                const auto mix = [&](float a, float b) { return int(std::lround(255 * (a * edge + b * under))); };
                rows[size_t(k)][x] = qRgba(mix(accent.redF(), ink.redF()), mix(accent.greenF(), ink.greenF()), mix(accent.blueF(), ink.blueF()),
                                           int(std::lround(255 * (edge + under))));
            }
        }
    }
    for (QImage &image : images)
        image = image.scaled(2 * size, 2 * size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    return images;
}

// --- which apps, and their pictures ---------------------------------------------

namespace
{
bool isIconName(const QString &name)
{
    static const QRegularExpression shape(QStringLiteral("\\A[A-Za-z0-9_][A-Za-z0-9 ._+@-]{0,199}\\z"));
    return shape.match(name).hasMatch();
}

struct AppFile {
    QString icon;
    bool shown = true; // in Start
    bool gone = false; // taken away by the person
};
AppFile readApp(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    AppFile app;
    bool entry = false;
    while (!file.atEnd()) {
        const QByteArray line = file.readLine(4096).trimmed();
        if (line.startsWith('[')) {
            if (entry)
                break;
            entry = line == "[Desktop Entry]";
        } else if (entry && line.startsWith("Icon=")) {
            app.icon = QString::fromUtf8(line.mid(5)).trimmed();
        } else if (entry && line == "NoDisplay=true") {
            app.shown = false;
        } else if (entry && line == "Hidden=true") {
            app.gone = true;
        }
    }
    return app;
}

QString largestIn(const QString &theme, const QString &name)
{
    static const QStringList sizes{QStringLiteral("scalable"), QStringLiteral("512x512"), QStringLiteral("256x256"), QStringLiteral("192x192"),
                                   QStringLiteral("128x128"),  QStringLiteral("96x96"),   QStringLiteral("72x72"),   QStringLiteral("64x64"),
                                   QStringLiteral("48x48"),    QStringLiteral("32x32")};
    for (const QString &size : sizes) {
        for (const char *ending : {".svg", ".svgz", ".png"}) {
            const QString path = theme + QLatin1Char('/') + size + QStringLiteral("/apps/") + name + QLatin1String(ending);
            if (QFileInfo(path).isFile())
                return path;
        }
    }
    return {};
}

//* where Raye's themes find the icon of an app: their own, those they inherit
//* (Breeze, Papirus), then the app's
QString pictureOf(const QString &name, const QString &home, const QStringList &system)
{
    for (const QString &own : {QStringLiteral("/icons/Raye/apps/scalable/"), QStringLiteral("/icons/Raye/apps/48/"), QStringLiteral("/icons/breeze/apps/48/")}) {
        for (const QString &dir : system) {
            if (const QString path = dir + own + name + QStringLiteral(".svg"); QFileInfo(path).isFile())
                return path;
        }
    }
    for (const QString &dir : system) {
        if (const QString path = largestIn(dir + QStringLiteral("/icons/Papirus"), name); !path.isEmpty())
            return path;
    }
    const QStringList data = system + QStringList{home};
    for (const QString &dir : data) {
        if (const QString path = largestIn(dir + QStringLiteral("/icons/hicolor"), name); !path.isEmpty())
            return path;
    }
    for (const QString &dir : data) {
        for (const char *ending : {".svg", ".png"}) {
            if (const QString path = dir + QStringLiteral("/pixmaps/") + name + QLatin1String(ending); QFileInfo(path).isFile())
                return path;
        }
    }
    return {};
}
}

QList<AppPicture> appPictures(const QString &home, const QStringList &system)
{
    const QStringList data = QStringList{home} + system;
    QStringList names;
    QSet<QString> seenApps, seenIcons;
    for (const QString &dir : data) {
        const QString base = dir + QStringLiteral("/applications/");
        for (QDirIterator it(base, {QStringLiteral("*.desktop")}, QDir::Files, QDirIterator::Subdirectories); it.hasNext();) {
            const QString path = it.next();
            // a file of the person's own takes the place of the system's
            const QString id = path.mid(base.size()).replace(QLatin1Char('/'), QLatin1Char('-'));
            if (seenApps.contains(id))
                continue;
            const AppFile app = readApp(path);
            // Raye keeps some programs out of Start with a file of its own
            // (Okular): their window is on the taskbar all the same, so the
            // program's file below it is read too
            if (app.shown || app.gone)
                seenApps.insert(id);
            const QString icon = app.shown && !app.gone ? app.icon : QString();
            if (isIconName(icon) && icon != logo && !seenIcons.contains(icon)) {
                seenIcons.insert(icon);
                names << icon;
            }
        }
    }
    names.sort();
    QList<AppPicture> out;
    for (const QString &name : std::as_const(names)) {
        const QString file = pictureOf(name, home, system);
        if (!file.isEmpty() && out.size() < MostApps)
            out << AppPicture{name, QFileInfo(file).canonicalFilePath()};
    }
    // the other names Raye has for the same drawing: a window may use one
    QHash<QString, QString> drawn;
    for (const AppPicture &app : std::as_const(out))
        drawn.insert(app.file, app.name);
    for (const QString &dir : system) {
        const QFileInfoList aliases = QDir(dir + QStringLiteral("/icons/Raye/apps/scalable")).entryInfoList({QStringLiteral("*.svg")}, QDir::Files);
        for (const QFileInfo &alias : aliases) {
            const QString name = alias.completeBaseName();
            if (drawn.contains(alias.canonicalFilePath()) && !seenIcons.contains(name)) {
                seenIcons.insert(name);
                out << AppPicture{name, alias.canonicalFilePath()};
            }
        }
    }
    return out;
}

QImage readPicture(const QString &file)
{
    if (QFileInfo(file).size() > LargestFile)
        return {};
    QImageReader reader(file);
    const QSize size = reader.size();
    if (!size.isValid() || size.width() > 4096 || size.height() > 4096)
        return {};
    if (reader.format().startsWith("svg"))
        reader.setScaledSize(size.scaled(Grid, Grid, Qt::KeepAspectRatio));
    return reader.read();
}

QByteArray svgAround(const QImage &image, int size)
{
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    if (image.isNull() || !image.save(&buffer, "PNG"))
        return {};
    const QByteArray side = QByteArray::number(size);
    return "<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:xlink=\"http://www.w3.org/1999/xlink\" width=\"" + side + "\" height=\"" + side
        + "\" viewBox=\"0 0 " + side + ' ' + side + "\"><image width=\"" + side + "\" height=\"" + side + "\" xlink:href=\"data:image/png;base64,"
        + png.toBase64() + "\"/></svg>\n";
}
}
