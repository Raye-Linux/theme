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

QString Overlay::stamp(const QColor &accent, const QList<AppPicture> *oneColor, const QColor &stroke, const QStringList *own) const
{
    QString out = QStringLiteral("%1 %2").arg(Version).arg(accent.isValid() ? accent.name() : QStringLiteral("shipped"));
    for (const QString &theme : themes) {
        // the package system renews this file whenever an icon comes or goes
        const QFileInfo cache(m_system + QLatin1Char('/') + theme + QStringLiteral("/icon-theme.cache"));
        out += QStringLiteral(" %1").arg(cache.exists() ? cache.lastModified().toMSecsSinceEpoch() : 0);
    }
    if (oneColor) {
        QCryptographicHash apps(QCryptographicHash::Sha1);
        for (const AppPicture &app : *oneColor) {
            const QFileInfo file(app.file);
            apps.addData(QStringLiteral("%1\n%2\n%3\n").arg(app.name, app.file).arg(file.lastModified().toMSecsSinceEpoch()).toUtf8());
        }
        out += QStringLiteral(" one-color %1 %2").arg(stroke.name(), QString::fromLatin1(apps.result().toHex()));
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

QStringList Overlay::drawHats(const QString &hats, const QColor &accent, const QStringList *leaveOut, QHash<QString, QByteArray> &drawings,
                              QHash<QString, QString> &targets) const
{
    const QString root = QFileInfo(m_system).canonicalFilePath() + QLatin1Char('/');
    QStringList names;
    const auto add = [&](const QString &name, const QByteArray &data) {
        names << name;
        targets.insert(name, root + name);
        drawings.insert(root + name, data);
    };
    for (const QString &theme : {lightTheme, darkTheme}) {
        const QString name = theme + QStringLiteral("/index.theme");
        QByteArray index = readAll(root + name);
        if (index.contains(seasonFolder.toUtf8())) {
            add(name, index.replace(seasonFolder.toUtf8(), ownHats.toUtf8()));
        }
    }
    if (!leaveOut) {
        return names;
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
    return names;
}

QStringList Overlay::drawApps(const QList<AppPicture> &apps, const QColor &stroke, QHash<QString, QByteArray> &drawings,
                              QHash<QString, QString> &targets) const
{
    QStringList names;
    const QList<Paint> paints{paintFor(stroke, false), paintFor(stroke, true)}; // as the themes below
    const QString root = QFileInfo(m_system).canonicalFilePath() + QLatin1Char('/');
    QHash<QString, QString> first; // the app that brought a picture first
    for (const AppPicture &app : apps) {
        const QString shown = first.value(app.file, app.name);
        const bool again = first.contains(app.file);
        const OneColor drawing(again ? QImage() : readPicture(app.file));
        if (!again && !drawing.usable()) {
            continue;
        }
        first.insert(app.file, shown);
        // both themes have the same folders
        const QStringList folders = QDir(root + lightTheme + QStringLiteral("/apps")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &folder : folders) {
            constexpr int Large = 128; // "scalable"
            const int size = folder.toInt() > 0 ? folder.toInt() : Large;
            const QStringList both{lightTheme, darkTheme};
            const QList<QImage> pictures = again ? QList<QImage>() : drawing.draw(size, paints);
            for (qsizetype i = 0; i < both.size(); ++i) {
                const QString &theme = both.at(i);
                const QString place = theme + QStringLiteral("/apps/") + folder + QLatin1Char('/');
                const QString name = place + app.name + QStringLiteral(".svg");
                const QString target = root + place + shown + QStringLiteral(".svg");
                if (!again) {
                    drawings.insert(target, svgAround(pictures.at(i), size));
                }
                names << name;
                targets.insert(name, target);
            }
        }
    }
    return names;
}

QStringList Overlay::written() const
{
    return QString::fromUtf8(readAll(m_state + QStringLiteral("/files"))).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
}

Overlay::Result Overlay::update(const QColor &wanted, const QList<AppPicture> *oneColor, const QColor &stroke)
{
    const QColor accent = wanted.isValid() && wanted.rgb() != shippedAccent.rgb() ? wanted : QColor();
    const QString note = m_state + QStringLiteral("/stamp");
    const QStringList before = written();
    const QSet<QString> ours(before.cbegin(), before.cend());
    const QString hats = this->hats();
    const QStringList own = hats.isEmpty() ? QStringList() : ownPictures(hats, ours);
    if (!accent.isValid() && before.isEmpty() && !oneColor && own.isEmpty()) {
        return Result::Unchanged;
    }
    const QString now = stamp(accent, oneColor, stroke, hats.isEmpty() ? nullptr : &own);
    if (QString::fromUtf8(readAll(note)) == now) {
        return Result::Unchanged;
    }

    const QDir user(m_user);
    QStringList after;
    // the list first: what is written below can always be taken away again
    const auto remember = [this](const QStringList &files) {
        return writeAll(m_state + QStringLiteral("/files"), files.join(QLatin1Char('\n')).toUtf8() + '\n');
    };
    if (accent.isValid() || oneColor || !own.isEmpty()) {
        QHash<QString, QByteArray> drawings;
        QHash<QString, QString> drawn;
        QStringList apps = oneColor ? drawApps(*oneColor, stroke, drawings, drawn) : QStringList();
        if (!hats.isEmpty()) {
            // icons in one colour are lines: no hat fits them
            apps += drawHats(hats, accent, oneColor ? nullptr : &own, drawings, drawn);
        }
        const Recolour recolour(accent.isValid() ? accent : shippedAccent);
        const QString root = QFileInfo(m_system).canonicalFilePath() + QLatin1Char('/');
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
        names += apps;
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
                made.insert(key, picture.isEmpty() ? recoloured(recolour, target) : drawings.value(target));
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
