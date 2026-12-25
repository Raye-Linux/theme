/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "overlay.h"
#include "recolour.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QHash>
#include <QSaveFile>
#include <QSet>

#include <cstdio>
#include <utility>
#include <fcntl.h>
#include <unistd.h>

namespace Raye::Icons
{
namespace
{
// raise it when the shades or the choice of files change
constexpr int Version = 1;

const QStringList themes{QStringLiteral("Raye"), QStringLiteral("Raye-Dark"), QStringLiteral("hicolor")};

QByteArray readAll(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

//* An icon, whole or not at all. Left to the disk in its own time:
//* settle() waits once for all of them.
bool writeIcon(const QString &path, const QByteArray &data)
{
    if (!QDir().mkpath(QFileInfo(path).path())) {
        return false;
    }
    const QString part = path + QStringLiteral(".part");
    QFile file(part);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(data) != data.size() || !file.flush()) {
        file.remove();
        return false;
    }
    file.close();
    return std::rename(QFile::encodeName(part).constData(), QFile::encodeName(path).constData()) == 0;
}

void waitForDisk(const QString &folder)
{
    const int fd = ::open(QFile::encodeName(folder).constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd >= 0) {
        ::syncfs(fd);
        ::close(fd);
    }
}

bool writeAll(const QString &path, const QByteArray &data)
{
    if (!QDir().mkpath(QFileInfo(path).path())) {
        return false;
    }
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit();
}

//* A picture the person picked for an app in Settings, which marks it so.
//* It stays, even where an icon of ours was before.
bool isPersons(const QString &path)
{
    constexpr QByteArrayView mark("<!-- raye-app-icon -->");
    if (QFileInfo(path).isSymLink()) {
        return false;
    }
    QFile file(path);
    return file.open(QIODevice::ReadOnly) && file.read(mark.size()) == mark;
}

//* the pictures of a theme that can hold a violet of ours, relative to the icon folder
QStringList candidates(const QString &system, const QString &theme)
{
    QStringList out;
    QStringList filters{QStringLiteral("*.svg")};
    const bool shared = theme == QLatin1String("hicolor");
    if (shared) {
        // every program puts its icons there: only Raye's own
        filters = {QStringLiteral("org.raye.*.svg"), QStringLiteral("raye-*.svg"), QStringLiteral("raye-*.png")};
    }
    const QDir base(system);
    for (QDirIterator it(base.filePath(theme), filters, QDir::Files | QDir::System, QDirIterator::Subdirectories); it.hasNext();) {
        const QString path = base.relativeFilePath(it.next());
        // the line icons again, by their folder: thousands of files not to open
        if (!path.contains(QLatin1String("/actions/")) && !path.contains(QLatin1String("/cursors"))) {
            out << path;
        }
    }
    out.sort();
    return out;
}

const QString lightTheme = QStringLiteral("Raye");
const QString darkTheme = QStringLiteral("Raye-Dark");
const QStringList appThemes{lightTheme, darkTheme};

//* in pixels; "scalable" is drawn as the largest
int sizeOf(const QString &folder)
{
    constexpr int Large = 128;
    return folder.toInt() > 0 ? folder.toInt() : Large;
}

//* the small ones are lines in the colours of the palette, set when they are shown
bool isLines(const QByteArray &svg)
{
    return svg.contains("current-color-scheme");
}

//* On the holidays the icons with a hat come first in both themes (HOLIDAY in
//* art/icons/lib.py), in front of the person's own icons too. An index of ours
//* in the person's folder, which is read first, puts the person's in front.
const QString seasonFolder = QStringLiteral("../../../../run/raye-holiday-icons/icons");
const QString ownHats = QStringLiteral("../Raye/holiday");

QByteArray pngOf(const QImage &image)
{
    QByteArray data;
    QBuffer buffer(&data);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return data;
}

//* the logo with a hat is a picture inside of a drawing
QByteArray withPicture(const Recolour &recolour, QByteArray svg)
{
    constexpr QByteArrayView start("data:image/png;base64,");
    const qsizetype at = svg.indexOf(start);
    const qsizetype from = at + start.size(), to = at < 0 ? -1 : svg.indexOf('"', from);
    if (to < 0) {
        return svg;
    }
    const QImage image = recolour.image(QImage::fromData(QByteArray::fromBase64(svg.mid(from, to - from)), "PNG"));
    return image.isNull() ? svg : svg.replace(from, to - from, pngOf(image).toBase64());
}

QByteArray recoloured(const Recolour &recolour, const QString &path)
{
    if (!path.endsWith(QLatin1String(".png"))) {
        const QByteArray source = readAll(path);
        // the colours of the palette's sheet are set when the icon is drawn:
        // only a violet outside of it needs a picture of its own
        const qsizetype sheet = source.contains("current-color-scheme") ? source.indexOf("<style") : -1;
        const qsizetype end = sheet < 0 ? -1 : source.indexOf("</style>", sheet);
        if (end > 0 && recolour.svg(source.left(sheet) + source.mid(end)).isEmpty()) {
            return {};
        }
        return recolour.svg(source);
    }
    const QImage image = recolour.image(QImage(path));
    return image.isNull() ? QByteArray() : pngOf(image);
}
}

Overlay::Overlay(const QString &system, const QString &user, const QString &state)
    : m_system(system)
    , m_user(user)
    , m_state(state)
{
}

QString Overlay::root() const
{
    return QFileInfo(m_system).canonicalFilePath() + QLatin1Char('/');
}

QString Overlay::stamp(const QColor &accent, const QList<AppPicture> *apps, const QColor &stroke, const Style &style, const QStringList *own) const
{
    QString out = QStringLiteral("%1 %2").arg(Version).arg(accent.isValid() ? accent.name() : QStringLiteral("shipped"));
    for (const QString &theme : themes) {
        // the package system renews this file whenever an icon comes or goes
        const QFileInfo cache(m_system + QLatin1Char('/') + theme + QStringLiteral("/icon-theme.cache"));
        out += QStringLiteral(" %1").arg(cache.exists() ? cache.lastModified().toMSecsSinceEpoch() : 0);
    }
    if (apps) {
        QCryptographicHash all(QCryptographicHash::Sha1);
        for (const AppPicture &app : *apps) {
            const QFileInfo file(app.file);
            all.addData(QStringLiteral("%1\n%2\n%3\n").arg(app.name, app.file).arg(file.lastModified().toMSecsSinceEpoch()).toUtf8());
        }
        out += QStringLiteral(" style %1 %2 %3").arg(style.name(), stroke.name(), QString::fromLatin1(all.result().toHex()));
    }
    if (own) {
        out += QStringLiteral(" hats ") + own->join(QLatin1Char('/'));
    }
    return out + QLatin1Char('\n');
}

QString Overlay::hats() const
{
    return QFileInfo(m_system + QLatin1Char('/') + lightTheme + QLatin1Char('/') + seasonFolder).canonicalFilePath();
}

QStringList Overlay::ownPictures(const QString &hats, const QSet<QString> &ours) const
{
    QStringList names = QDir(hats + QStringLiteral("/48")).entryList({QStringLiteral("*.svg")}, QDir::Files);
    names.removeIf([&](const QString &file) {
        const QString name = lightTheme + QStringLiteral("/apps/48/") + file;
        const QString path = m_user + QLatin1Char('/') + name;
        return !QFileInfo::exists(path) || (ours.contains(name) && !isPersons(path));
    });
    return names;
}

void Overlay::drawHats(const QString &hats, const QColor &accent, const QStringList *leaveOut, Drawings &out) const
{
    const QString root = this->root();
    const auto add = [&](const QString &name, const QByteArray &data) {
        out.pictures.insert(root + name, data);
        out.add(name, root + name);
    };
    for (const QString &theme : appThemes) {
        const QString name = theme + QStringLiteral("/index.theme");
        QByteArray index = readAll(root + name);
        if (index.contains(seasonFolder.toUtf8())) {
            add(name, index.replace(seasonFolder.toUtf8(), ownHats.toUtf8()));
        }
    }
    if (!leaveOut) {
        return;
    }
    const Recolour recolour(accent.isValid() ? accent : shippedAccent);
    for (QDirIterator it(hats, {QStringLiteral("*.svg")}, QDir::Files, QDirIterator::Subdirectories); it.hasNext();) {
        const QString path = it.next();
        if (leaveOut->contains(it.fileName())) {
            continue;
        }
        const QByteArray source = readAll(path);
        const QByteArray shades = accent.isValid() ? recolour.svg(source) : QByteArray();
        const QByteArray drawing = shades.isEmpty() ? source : shades;
        add(lightTheme + QStringLiteral("/holiday") + path.mid(hats.size()), accent.isValid() ? withPicture(recolour, drawing) : drawing);
    }
}

void Overlay::drawInOneColor(const QList<AppPicture> &apps, const QColor &stroke, const Style &style, Drawings &out) const
{
    const QString root = this->root();
    QList<Paint> paints{paintFor(stroke, false), paintFor(stroke, true)}; // as appThemes
    // its line is in the accent until the person chooses an outline
    if (style.outline != Style::Outline::Off) {
        paints[0].line = lineColor(style.line, stroke, false);
        paints[1].line = lineColor(style.line, stroke, true);
    }
    QHash<QString, QString> first; // the app that brought a picture first
    // both themes have the same folders
    const QStringList folders = QDir(root + lightTheme + QStringLiteral("/apps")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const AppPicture &app : apps) {
        const QString shown = first.value(app.file, app.name);
        const bool again = first.contains(app.file);
        const OneColor drawing(again ? QImage() : readPicture(app.file));
        if (!again && !drawing.usable()) {
            continue;
        }
        first.insert(app.file, shown);
        for (const QString &folder : folders) {
            const int size = sizeOf(folder);
            const QList<QImage> pictures = again ? QList<QImage>() : drawing.draw(size, paints, style.outline == Style::Outline::Thick);
            for (qsizetype i = 0; i < appThemes.size(); ++i) {
                const QString place = appThemes.at(i) + QStringLiteral("/apps/") + folder + QLatin1Char('/');
                const QString target = root + place + shown + QStringLiteral(".svg");
                if (!again) {
                    out.pictures.insert(target, svgAround(pictures.at(i), size));
                }
                out.add(place + app.name + QStringLiteral(".svg"), target);
            }
        }
    }
}

namespace
{
//* An icon in the style of the person. Empty: there is nothing to draw from.
//* It remembers the last one: most are the same for night and day.
class Stylist
{
public:
    Stylist(const Style &style, const QColor &stroke)
        : m_style(style)
        , m_stroke(stroke)
    {
    }

    QByteArray svg(const QByteArray &source, int size, bool night)
    {
        return draw(source, size, night, [&source](int pixels) { return readSvg(source, pixels); });
    }
    //* `picture` was read from `file`
    QByteArray picture(const QImage &picture, const QString &file, int size, bool night)
    {
        return draw(file.toUtf8(), size, night, [&picture](int pixels) {
            return picture.isNull() ? picture : picture.scaled(pixels, pixels, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        });
    }

private:
    template<typename Read>
    QByteArray draw(const QByteArray &from, int size, bool night, Read read)
    {
        const bool line = m_style.outline != Style::Outline::Off;
        const QColor color = line ? lineColor(m_style.line, m_stroke, night) : QColor();
        const QByteArray key = from + QByteArray::number(size);
        if (key != m_key) {
            m_key = key;
            m_image = read(line ? gridFor(size) : 2 * size);
            if (!m_image.isNull() && m_style.colors == Style::Colors::Dark) {
                m_image = darkened(m_image);
            }
        } else if (color == m_color) {
            return m_last;
        }
        m_color = color;
        const bool thick = m_style.outline == Style::Outline::Thick;
        m_last = svgAround(line && !m_image.isNull() ? outlined(m_image, size, thick, color) : m_image, size);
        return m_last;
    }

    Style m_style;
    QColor m_stroke;
    QByteArray m_key;
    QImage m_image; // in its colours, without the line
    QColor m_color; // of the line of m_last
    QByteArray m_last;
};

QByteArray inAccent(const Recolour &recolour, const QString &path)
{
    const QByteArray changed = recoloured(recolour, path);
    return changed.isEmpty() ? readAll(path) : changed;
}
}

void Overlay::drawApps(const QList<AppPicture> &apps, const QColor &accent, const QColor &stroke, const Style &style, Drawings &out) const
{
    const QString root = this->root();
    const Recolour recolour(accent.isValid() ? accent : shippedAccent);
    Stylist stylist(style, stroke);
    QHash<QString, QString> first; // the app that brought a picture first
    const QStringList folders = QDir(root + lightTheme + QStringLiteral("/apps")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const AppPicture &app : apps) {
        const QString shown = first.value(app.file, app.name);
        const bool again = first.contains(app.file);
        const bool rayes = app.file.startsWith(root + lightTheme + QLatin1Char('/'));
        // one in the colours of the palette stays: it is drawn when it is shown
        const bool lines = !again && app.file.endsWith(QLatin1String(".svg")) && isLines(readAll(app.file));
        const QImage picture = again || rayes || lines ? QImage() : readPicture(app.file);
        if (!again && (lines || (!rayes && picture.isNull()))) {
            continue;
        }
        first.insert(app.file, shown);
        for (const QString &folder : folders) {
            const int size = sizeOf(folder);
            for (const QString &theme : appThemes) {
                const QString place = theme + QStringLiteral("/apps/") + folder + QLatin1Char('/');
                const QString target = root + place + shown + QStringLiteral(".svg");
                if (!again) {
                    const bool night = theme == darkTheme;
                    QByteArray made;
                    if (rayes) {
                        // Raye draws its icons for each size
                        const QString own = root + place + QFileInfo(app.file).fileName();
                        const bool there = QFileInfo::exists(own) && !isLines(readAll(own));
                        made = stylist.svg(inAccent(recolour, there ? own : app.file), size, night);
                    } else {
                        made = stylist.picture(picture, app.file, size, night);
                    }
                    if (made.isEmpty()) {
                        continue;
                    }
                    out.pictures.insert(target, made);
                }
                if (out.pictures.contains(target)) {
                    out.add(place + app.name + QStringLiteral(".svg"), target);
                }
            }
        }
    }
}

void Overlay::drawPlaces(const QColor &accent, const QColor &stroke, const Style &style, Drawings &out) const
{
    const QString root = this->root();
    const Recolour recolour(accent.isValid() ? accent : shippedAccent);
    Stylist stylist(style, stroke);
    for (const QString &theme : appThemes) {
        const QStringList folders = QDir(root + theme + QStringLiteral("/places")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &folder : folders) {
            const QString place = theme + QStringLiteral("/places/") + folder + QLatin1Char('/');
            const QFileInfoList files = QDir(root + place).entryInfoList({QStringLiteral("*.svg")}, QDir::Files);
            for (const QFileInfo &file : files) {
                const QString name = place + file.fileName();
                // the line may differ from the one of the other theme
                const QString target = file.canonicalFilePath().startsWith(root + theme + QLatin1Char('/')) ? file.canonicalFilePath() : root + name;
                if (!out.pictures.contains(target)) {
                    const QByteArray source = readAll(target);
                    const QByteArray made = isLines(source) ? QByteArray() : stylist.svg(inAccent(recolour, target), sizeOf(folder), theme == darkTheme);
                    if (made.isEmpty()) {
                        continue;
                    }
                    out.pictures.insert(target, made);
                }
                out.add(name, target);
            }
        }
    }
    // other names that lead to them, as the one for the file type "folder"
    for (const QString &theme : appThemes) {
        QDirIterator all(root + theme, {QStringLiteral("*.svg")}, QDir::Files, QDirIterator::Subdirectories);
        while (all.hasNext()) {
            const QFileInfo file(all.next());
            const QString name = file.filePath().mid(root.size());
            // one step: the place at the end may be the one of the other theme
            const QString next = file.isSymLink() ? QDir::cleanPath(file.symLinkTarget()).mid(root.size()) : QString();
            if (next.startsWith(theme + QStringLiteral("/places/")) && !out.targets.contains(name) && out.targets.contains(next)) {
                out.add(name, out.targets.value(next));
            }
        }
    }
}

QStringList Overlay::written() const
{
    return QString::fromUtf8(readAll(m_state + QStringLiteral("/files"))).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
}

Overlay::Result Overlay::update(const QColor &wanted, const QList<AppPicture> *apps, const QColor &stroke, const Style &style)
{
    const QColor accent = wanted.isValid() && wanted.rgb() != shippedAccent.rgb() ? wanted : QColor();
    const QString note = m_state + QStringLiteral("/stamp");
    const QStringList before = written();
    const QSet<QString> ours(before.cbegin(), before.cend());
    const QString hats = this->hats();
    const QStringList picked = hats.isEmpty() ? QStringList() : ownPictures(hats, ours);
    if (!accent.isValid() && before.isEmpty() && !apps && picked.isEmpty()) {
        return Result::Unchanged;
    }
    const QString now = stamp(accent, apps, stroke, style, hats.isEmpty() ? nullptr : &picked);
    if (QString::fromUtf8(readAll(note)) == now) {
        return Result::Unchanged;
    }

    const QDir user(m_user);
    QStringList after;
    // the list first: what is written below can always be taken away again
    const auto remember = [this](const QStringList &files) {
        return writeAll(m_state + QStringLiteral("/files"), files.join(QLatin1Char('\n')).toUtf8() + '\n');
    };
    if (accent.isValid() || apps || !picked.isEmpty()) {
        Drawings own;
        if (apps && style.colors == Style::Colors::One) {
            drawInOneColor(*apps, stroke, style, own);
        } else if (apps) {
            drawApps(*apps, accent, stroke, style, own);
            drawPlaces(accent, stroke, style, own);
        }
        if (!hats.isEmpty()) {
            // the hat is not drawn for a style the person chose
            drawHats(hats, accent, apps ? nullptr : &picked, own);
        }
        const QHash<QString, QString> &drawn = own.targets;
        const Recolour recolour(accent.isValid() ? accent : shippedAccent);
        const QString root = this->root();
        QHash<QString, QByteArray> made; // by the file a name leads to
        QStringList names;
        for (const QString &theme : themes) {
            if (accent.isValid()) {
                names += candidates(m_system, theme);
            }
        }
        names.removeIf([&drawn](const QString &name) {
            return drawn.contains(name);
        });
        names += own.names;
        QHash<QString, QString> targets;
        for (const QString &name : std::as_const(names)) {
            const QString picture = drawn.value(name);
            const QString target = picture.isEmpty() ? QFileInfo(m_system + QLatin1Char('/') + name).canonicalFilePath() : picture;
            // a name that leads out of the icon folder is not our drawing
            if (!target.startsWith(root)) {
                continue;
            }
            const QString key = picture.isEmpty() ? target : name;
            if (!made.contains(key)) {
                made.insert(key, picture.isEmpty() ? recoloured(recolour, target) : own.pictures.value(target));
            }
            const QFileInfo there(user.filePath(name));
            const bool foreign = (there.exists() || there.isSymLink()) && (!ours.contains(name) || isPersons(there.filePath()));
            if (!made.value(key).isEmpty() && !foreign) {
                after << name;
                targets.insert(name, target);
            }
        }
        QStringList all = before + after;
        all.removeDuplicates();
        if (!remember(all)) {
            return Result::Failed;
        }
        const QSet<QString> kept(after.cbegin(), after.cend());
        for (const QString &name : std::as_const(after)) {
            const QString path = user.filePath(name);
            const QString source = targets.value(name).mid(root.size());
            if (source != name && kept.contains(source)) {
                const QString link = QDir(QFileInfo(path).path()).relativeFilePath(user.filePath(source));
                if (QFileInfo(path).isSymLink() && QFile::symLinkTarget(path) == user.filePath(source)) {
                    continue;
                }
                QFile::remove(path);
                if (!QDir().mkpath(QFileInfo(path).path()) || !QFile::link(link, path)) {
                    return Result::Failed;
                }
            } else {
                if (QFileInfo(path).isSymLink()) {
                    QFile::remove(path);
                }
                if (!writeIcon(path, made.value(drawn.contains(name) ? name : targets.value(name)))) {
                    return Result::Failed;
                }
            }
        }
    }

    const QSet<QString> kept(after.cbegin(), after.cend());
    for (const QString &name : before) {
        if (!kept.contains(name) && !isPersons(user.filePath(name))) {
            QFile::remove(user.filePath(name));
            // folders left empty go too, never the icon folder itself
            for (QString dir = QFileInfo(name).path(); dir != QLatin1String(".") && user.rmdir(dir);) {
                dir = QFileInfo(dir).path();
            }
        }
    }
    for (const QString &theme : themes) {
        // a cache of the person's folder older than the folder is not used
        QFile folder(user.filePath(theme));
        if (folder.open(QIODevice::ReadOnly)) {
            folder.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
        }
    }
    if (!remember(after)) {
        return Result::Failed;
    }
    m_pending = now;
    return Result::Changed;
}

bool Overlay::settle()
{
    if (m_pending.isEmpty()) {
        return true;
    }
    waitForDisk(m_user);
    return writeAll(m_state + QStringLiteral("/stamp"), std::exchange(m_pending, QString()).toUtf8());
}

QString Overlay::folder(const QColor &color)
{
    if (!color.isValid()) {
        return {};
    }
    const QString name = QStringLiteral("folder-raye-") + color.name(QColor::HexRgb).mid(1);
    const Recolour recolour(color);
    bool any = false;
    // both: neither falls back on the other, and a program that does not find
    // the name shows the normal folder
    for (const QString &theme : {QStringLiteral("Raye"), QStringLiteral("Raye-Dark")}) {
        const QDir places(m_system + QLatin1Char('/') + theme + QStringLiteral("/places"));
        const QByteArray full = readAll(places.filePath(QStringLiteral("48/folder.svg")));
        const QStringList sizes = places.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &size : sizes) {
            QByteArray source = readAll(places.filePath(size + QStringLiteral("/folder.svg")));
            // the small ones are lines in the colours of the palette: they can not
            // hold a colour of their own, the full drawing can
            if (source.contains("current-color-scheme")) {
                source = full;
            }
            const QByteArray data = recolour.svg(source);
            if (data.isEmpty()) {
                continue;
            }
            const QString target = QStringLiteral("%1/%2/places/%3/%4.svg").arg(m_user, theme, size, name);
            if (readAll(target) != data && !writeAll(target, data)) {
                return {};
            }
            any = true;
        }
    }
    return any ? name : QString();
}
}
