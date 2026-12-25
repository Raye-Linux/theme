/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "lookaccent.h"
#include "onecolor.h"
#include "overlay.h"
#include "recolour.h"

#include <QDir>
#include <QElapsedTimer>
#include <QDirIterator>
#include <QFile>
#include <QPainter>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>
#include <functional>

using namespace Raye::Icons;

class AccentIconsTest : public QObject
{
    Q_OBJECT
private:
    static double luminance(const QColor &c)
    {
        const auto lin = [](double v) {
            return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
        };
        return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
    }
    static void put(const QString &path, const QByteArray &data)
    {
        QVERIFY(QDir().mkpath(QFileInfo(path).path()));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(data);
    }
    static QByteArray get(const QString &path)
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("missing");
    }

private Q_SLOTS:
    void shades_data()
    {
        QTest::addColumn<QColor>("accent");
        for (const char *hex : {"#2672d9", "#1a9c4b", "#e8730c", "#e0479e", "#7a7a80", "#ffee33", "#101018", "#ffffff", "#000000"}) {
            QTest::newRow(hex) << QColor(QLatin1String(hex));
        }
    }
    void shades()
    {
        QFETCH(QColor, accent);
        const Recolour r(accent);
        // a white sign still reads on the tile, and the tile on both desktops
        const double tile = luminance(r.shade(shippedAccent));
        QVERIFY2(1.05 / (tile + 0.05) > 2.3, qPrintable(r.shade(shippedAccent).name()));
        QVERIFY2((tile + 0.05) / 0.05 > 1.9, qPrintable(r.shade(shippedAccent).name()));
        // light over dark stays light over dark
        QVERIFY(luminance(r.shade(QColor(0x9A, 0x70, 0xFF))) > luminance(r.shade(QColor(0x68, 0x3D, 0xCE))));
        // what has a meaning of its own never moves
        for (const char *hex : {"#ffffff", "#000000", "#e5484d", "#30a46c", "#f5c542", "#888888"}) {
            QCOMPARE(r.shade(QColor(QLatin1String(hex))), QColor(QLatin1String(hex)));
        }
        if (accent == QColor(0x7A, 0x7A, 0x80)) {
            QVERIFY(r.shade(shippedAccent).hslSaturationF() < 0.1);
        }
    }

    void onlyViolet()
    {
        const Recolour r(QColor(0x26, 0x72, 0xD9));
        QVERIFY(r.svg("<svg><path fill=\"#e5484d\"/></svg>").isEmpty());
        const QByteArray out = r.svg("<svg id=\"#7b3cffx\"><path fill=\"#7B3CFF\"/><path fill=\"#fff\"/></svg>");
        QVERIFY(out.contains("#7b3cffx"));
        QVERIFY(!out.contains("#7B3CFF"));
        QVERIFY(out.contains("#fff"));
    }

    void overlay()
    {
        QTemporaryDir dir;
        const QString sys = dir.filePath(QStringLiteral("sys"));
        const QString user = dir.filePath(QStringLiteral("user"));
        const QByteArray violet("<svg><path fill=\"#7b3cff\"/></svg>");
        put(sys + QStringLiteral("/Raye/places/48/folder.svg"), violet);
        put(sys + QStringLiteral("/Raye/places/48/drive.svg"), "<svg><path fill=\"#888888\"/></svg>");
        put(sys + QStringLiteral("/Raye/actions/16/line.svg"), violet);
        QVERIFY(QFile::link(QStringLiteral("folder.svg"), sys + QStringLiteral("/Raye/places/48/inode-directory.svg")));
        QVERIFY(QDir().mkpath(sys + QStringLiteral("/Raye-Dark/places/48")));
        QVERIFY(QFile::link(QStringLiteral("../../../Raye/places/48/folder.svg"), sys + QStringLiteral("/Raye-Dark/places/48/folder.svg")));
        put(sys + QStringLiteral("/hicolor/scalable/apps/org.raye.store.svg"), violet);
        put(sys + QStringLiteral("/hicolor/scalable/apps/other.svg"), violet);
        put(sys + QStringLiteral("/hicolor/scalable/apps/org.raye.mine.svg"), violet);
        const QByteArray sheet("<svg><style id=\"current-color-scheme\">.ColorScheme-Highlight{color:#6A2FE6}</style>");
        put(sys + QStringLiteral("/Raye/places/48/line.svg"), sheet + "</svg>");
        put(sys + QStringLiteral("/Raye/places/48/mixed.svg"), sheet + "<path fill=\"#7b3cff\"/></svg>");
        put(sys + QStringLiteral("/Raye/places/16/folder.svg"), sheet + "</svg>");
        // the person's own file
        put(user + QStringLiteral("/hicolor/scalable/apps/org.raye.mine.svg"), "mine");

        Overlay o(sys, user, dir.filePath(QStringLiteral("state")));
        QCOMPARE(o.update(shippedAccent), Overlay::Result::Unchanged);
        QVERIFY(!QFileInfo::exists(user + QStringLiteral("/Raye")));

        const QColor blue(0x26, 0x72, 0xD9);
        QCOMPARE(o.update(blue), Overlay::Result::Changed);
        QVERIFY(o.settle());
        QCOMPARE(o.update(blue), Overlay::Result::Unchanged);
        const QByteArray made = Recolour(blue).svg(violet);
        QCOMPARE(get(user + QStringLiteral("/Raye/places/48/folder.svg")), made);
        QCOMPARE(get(user + QStringLiteral("/Raye/places/48/inode-directory.svg")), made);
        QCOMPARE(get(user + QStringLiteral("/Raye-Dark/places/48/folder.svg")), made);
        QCOMPARE(get(user + QStringLiteral("/hicolor/scalable/apps/org.raye.store.svg")), made);
        QVERIFY(!QFileInfo::exists(user + QStringLiteral("/hicolor/scalable/apps/other.svg")));
        QVERIFY(!QFileInfo::exists(user + QStringLiteral("/Raye/places/48/drive.svg")));
        QVERIFY(!QFileInfo::exists(user + QStringLiteral("/Raye/actions")));
        QVERIFY(!QFileInfo::exists(user + QStringLiteral("/Raye/places/48/line.svg")));
        QVERIFY(QFileInfo::exists(user + QStringLiteral("/Raye/places/48/mixed.svg")));
        QCOMPARE(get(user + QStringLiteral("/hicolor/scalable/apps/org.raye.mine.svg")), QByteArray("mine"));

        // an icon package is renewed: a name goes, the icons are made again
        QVERIFY(QFile::remove(sys + QStringLiteral("/hicolor/scalable/apps/org.raye.store.svg")));
        put(sys + QStringLiteral("/hicolor/icon-theme.cache"), "x");
        QCOMPARE(o.update(blue), Overlay::Result::Changed);
        QVERIFY(o.settle());
        QVERIFY(!QFileInfo::exists(user + QStringLiteral("/hicolor/scalable/apps/org.raye.store.svg")));

        QCOMPARE(o.folder(QColor(0xE8, 0x73, 0x0C)), QStringLiteral("folder-raye-e8730c"));
        QVERIFY(QFileInfo::exists(user + QStringLiteral("/Raye/places/48/folder-raye-e8730c.svg")));
        // in the dark theme too, and the small line icon becomes the full drawing
        const QByteArray orange = Recolour(QColor(0xE8, 0x73, 0x0C)).svg(violet);
        QCOMPARE(get(user + QStringLiteral("/Raye-Dark/places/48/folder-raye-e8730c.svg")), orange);
        QCOMPARE(get(user + QStringLiteral("/Raye/places/16/folder-raye-e8730c.svg")), orange);

        // back to the shipped accent: ours go, theirs stay
        QCOMPARE(o.update(QColor()), Overlay::Result::Changed);
        QVERIFY(o.settle());
        QVERIFY(!QFileInfo::exists(user + QStringLiteral("/Raye/places/48/folder.svg")));
        QVERIFY(!QFileInfo::exists(user + QStringLiteral("/Raye-Dark/places/48/folder.svg")));
        QVERIFY(QFileInfo::exists(user + QStringLiteral("/Raye/places/48/folder-raye-e8730c.svg")));
        QCOMPARE(get(user + QStringLiteral("/hicolor/scalable/apps/org.raye.mine.svg")), QByteArray("mine"));
        QCOMPARE(o.update(QColor()), Overlay::Result::Unchanged);
    }

    // the icons with a hat take the accent, and never hide a picture of the person
    void hats()
    {
        QTemporaryDir dir;
        const QString sys = dir.filePath(QStringLiteral("usr/share/icons")), user = dir.filePath(QStringLiteral("home/icons"));
        const QString icons = QStringLiteral(RAYE_ICONS_DIR), link = dir.filePath(QStringLiteral("run/raye-holiday-icons/icons"));
        const QByteArray violet("<svg><path fill=\"#7b3cff\"/></svg>");
        for (const QString &theme : {QStringLiteral("/Raye"), QStringLiteral("/Raye-Dark")}) {
            put(sys + theme + QStringLiteral("/index.theme"), get(icons + theme + QStringLiteral("/index.theme")));
            put(sys + theme + QStringLiteral("/apps/48/org.raye.files.svg"), violet);
            put(sys + theme + QStringLiteral("/apps/48/org.raye.store.svg"), violet);
        }
        QVERIFY(QDir().mkpath(QFileInfo(link).path()));
        const QString index = user + QStringLiteral("/Raye/index.theme"), files = user + QStringLiteral("/Raye/holiday/48/org.raye.files.svg");
        const QString eye = user + QStringLiteral("/Raye/holiday/48/raye-eye.svg"), store = user + QStringLiteral("/Raye/holiday/48/org.raye.store.svg");
        const QByteArray hat = get(icons + QStringLiteral("/holiday/48/org.raye.files.svg"));
        const QColor blue(0x26, 0x72, 0xD9);
        Overlay o(sys, user, dir.filePath(QStringLiteral("state")));
        const auto run = [&o](const QColor &accent, const QList<AppPicture> *apps = nullptr) {
            const Overlay::Result r = o.update(accent, apps, accent);
            return o.settle() ? r : Overlay::Result::Failed;
        };

        QCOMPARE(run(blue), Overlay::Result::Changed);
        QVERIFY(!QFileInfo::exists(index));
        // the first day
        QVERIFY(QFile::link(icons + QStringLiteral("/holiday"), link));
        QCOMPARE(run(blue), Overlay::Result::Changed);
        QCOMPARE(run(blue), Overlay::Result::Unchanged);
        for (const QString &theme : {QStringLiteral("/Raye"), QStringLiteral("/Raye-Dark")}) {
            const QByteArray list = get(user + theme + QStringLiteral("/index.theme"));
            QVERIFY(list.contains("\nDirectories=../Raye/holiday/16,") && list.contains("\n[../Raye/holiday/scalable]\n"));
            QVERIFY(!list.contains("raye-holiday-icons"));
        }
        QCOMPARE(get(files), Recolour(blue).svg(hat));
        QVERIFY(get(files) != hat);
        // the picture inside the logo too; the hat itself keeps its red
        QVERIFY(get(eye) != get(icons + QStringLiteral("/holiday/48/raye-eye.svg")));
        const QImage logo = readPicture(eye), before = readPicture(icons + QStringLiteral("/holiday/48/raye-eye.svg"));
        QVERIFY(!logo.isNull() && logo.size() == before.size());
        int red = 0;
        for (int y = 0; y < logo.height(); ++y) {
            for (int x = 0; x < logo.width(); ++x) {
                const QColor now = logo.pixelColor(x, y), then = before.pixelColor(x, y);
                QVERIFY(now.alpha() < 200 || now.hslSaturation() < 90 || now.hslHue() < 262 || now.hslHue() > 330);
                if (then.alpha() == 255 && then.hslSaturation() > 150 && (then.hslHue() < 12 || then.hslHue() > 345)) {
                    ++red;
                    QCOMPARE(now, then);
                }
            }
        }
        QVERIFY(red > 50);

        // one colour: lines, without a hat
        const QList<AppPicture> none;
        QCOMPARE(run(blue, &none), Overlay::Result::Changed);
        QVERIFY(QFileInfo::exists(index) && !QFileInfo::exists(files));

        // the usual colours need nothing of ours
        QCOMPARE(run(QColor()), Overlay::Result::Changed);
        QVERIFY(!QFileInfo::exists(user + QStringLiteral("/Raye")));
        // until the person picks a picture: that one shows, the others keep their hat
        const QByteArray picture("<!-- raye-app-icon --><svg/>");
        put(user + QStringLiteral("/Raye/apps/48/org.raye.files.svg"), picture);
        QCOMPARE(run(QColor()), Overlay::Result::Changed);
        QVERIFY(QFileInfo::exists(index) && !QFileInfo::exists(files));
        QCOMPARE(get(store), get(icons + QStringLiteral("/holiday/48/org.raye.store.svg")));

        // the days are over: nothing of it stays
        QVERIFY(QFile::remove(link));
        QCOMPARE(run(QColor()), Overlay::Result::Changed);
        QVERIFY(!QFileInfo::exists(index) && !QFileInfo::exists(store));
        QCOMPARE(get(user + QStringLiteral("/Raye/apps/48/org.raye.files.svg")), picture);
    }

    // each look is complete: its own accent, until the person chooses one
    void accentOfTheLook()
    {
        const QColor seven = accentOfLook(get(QStringLiteral(RAYE_LOOKS_DIR "/windows7/look.json")));
        QVERIFY(seven.isValid());
        QVERIFY(!accentOfLook(get(QStringLiteral(RAYE_LOOKS_DIR "/windows10/look.json"))).isValid());
        QVERIFY(!accentOfLook("not json").isValid());

        const QColor green(0x1A, 0x9C, 0x4B);
        QCOMPARE(accentInUse(QColor(), false, seven), seven);
        QCOMPARE(accentInUse(shippedAccent, false, seven), seven);
        QCOMPARE(accentInUse(shippedAccent, true, seven), shippedAccent);
        QCOMPARE(accentInUse(green, false, seven), green);
        QVERIFY(!accentInUse(QColor(), false, QColor()).isValid());

        QCOMPARE(lookFile(QStringLiteral("windows7")), QStringLiteral("raye/looks/windows7/look.json"));
        QVERIFY(lookFile(QStringLiteral("../../x")).isEmpty());
        QVERIFY(lookFile(QString()).isEmpty());
    }

    // Settings puts the person's picture where an icon of ours was
    void personsPicture()
    {
        QTemporaryDir dir;
        const QString sys = dir.filePath(QStringLiteral("sys"));
        const QString user = dir.filePath(QStringLiteral("user"));
        const QByteArray violet("<svg><path fill=\"#7b3cff\"/></svg>");
        const QByteArray picture("<!-- raye-app-icon --><svg><path fill=\"#7b3cff\"/></svg>");
        put(sys + QStringLiteral("/Raye/apps/48/org.raye.store.svg"), violet);
        QVERIFY(QFile::link(QStringLiteral("org.raye.store.svg"), sys + QStringLiteral("/Raye/apps/48/shop.svg")));
        Overlay o(sys, user, dir.filePath(QStringLiteral("state")));
        QCOMPARE(o.update(QColor(0x26, 0x72, 0xD9)), Overlay::Result::Changed);
        QVERIFY(o.settle());
        const QString store = user + QStringLiteral("/Raye/apps/48/org.raye.store.svg");
        const QString shop = user + QStringLiteral("/Raye/apps/48/shop.svg");
        QVERIFY(QFileInfo(shop).isSymLink());
        put(store, picture);

        const QColor green(0x1A, 0x9C, 0x4B);
        QCOMPARE(o.update(green), Overlay::Result::Changed);
        QVERIFY(o.settle());
        QCOMPARE(get(store), picture);
        // another name of the same drawing stays ours
        QCOMPARE(get(shop), Recolour(green).svg(violet));

        QCOMPARE(o.update(QColor()), Overlay::Result::Changed);
        QVERIFY(o.settle());
        QCOMPARE(get(store), picture);
        QVERIFY(!QFileInfo::exists(shop));

        // taken back: the icon returns in the accent
        QVERIFY(QFile::remove(store));
        QCOMPARE(o.update(green), Overlay::Result::Changed);
        QVERIFY(o.settle());
        QCOMPARE(get(store), Recolour(green).svg(violet));
    }

    // a tile with a sign, a shape of its own, and what must stay as it is
    void oneColor()
    {
        const auto paint = [](const std::function<void(QPainter &)> &draw) {
            QImage image(128, 128, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter p(&image);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            draw(p);
            return image;
        };
        const QColor accent(0x26, 0x72, 0xD9);
        const OneColor tile(paint([](QPainter &p) {
            p.setBrush(QColor(200, 40, 60));
            p.drawRoundedRect(4, 4, 120, 120, 24, 24);
            p.fillRect(48, 48, 32, 32, Qt::white);
        }));
        QVERIFY(tile.usable() && tile.tile());
        for (const int size : {16, 20, 22, 24, 48}) {
            const QList<QImage> both = tile.draw(size, {{accent, Qt::white}, {accent, Qt::black}});
            const QImage night = both.at(0), day = both.at(1);
            QCOMPARE(night.size(), QSize(2 * size, 2 * size));
            QCOMPARE(night.pixelColor(size, size), QColor(Qt::white));
            QCOMPARE(day.pixelColor(size, size), QColor(Qt::black));
            // empty between the sign and the outline, the outline in the accent
            QVERIFY2(night.pixelColor(size, size / 2).alpha() < 30, qPrintable(QString::number(size)));
            bool line = false;
            for (int x = 0; x < size / 2; ++x) {
                const QColor c = night.pixelColor(x, size);
                line = line || (c.alpha() > 240 && std::abs(c.hue() - accent.hue()) < 6);
            }
            QVERIFY2(line, qPrintable(QString::number(size)));
        }
        const OneColor free(paint([](QPainter &p) {
            p.setBrush(QColor(250, 220, 40));
            p.drawPolygon(QPolygon({QPoint(64, 4), QPoint(124, 124), QPoint(64, 80), QPoint(4, 124)}));
            p.fillRect(56, 40, 16, 30, QColor(120, 30, 10));
        }));
        QVERIFY(free.usable() && !free.tile());
        // a tile with nothing on it, an empty picture, a speck, no picture
        QVERIFY(!OneColor(paint([](QPainter &p) {
                     p.setBrush(QColor(200, 40, 60));
                     p.drawRoundedRect(4, 4, 120, 120, 24, 24);
                 })).usable());
        QVERIFY(!OneColor(paint([](QPainter &) {})).usable());
        QVERIFY(!OneColor(paint([](QPainter &p) { p.fillRect(3, 3, 4, 4, Qt::red); })).usable());
        QVERIFY(!OneColor(QImage()).usable());
        QVERIFY(OneColor(QImage()).draw(24, {{accent, Qt::white}}).isEmpty());
    }

    // the line is seen on the taskbar whatever the accent
    void linesAreSeen()
    {
        for (const char *hex : {"#101018", "#2f5a3f", "#000000", "#ffffff", "#ffee33", "#7a7a80"}) {
            const double night = luminance(paintFor(QColor(QLatin1String(hex)), true).line), day = luminance(paintFor(QColor(QLatin1String(hex)), false).line);
            QVERIFY2((night + 0.05) / (luminance(QColor(0x1B, 0x1A, 0x20)) + 0.05) >= 2.55, hex);
            QVERIFY2((luminance(QColor(0xF3, 0xF2, 0xF6)) + 0.05) / (day + 0.05) >= 2.55, hex);
        }
        // one that is seen stays what the person chose
        QCOMPARE(paintFor(QColor(0x26, 0x72, 0xD9), true).line, QColor(0x26, 0x72, 0xD9));
        QCOMPARE(paintFor(shippedAccent, true).line, shippedAccent);
        QCOMPARE(paintFor(shippedAccent, false).line, shippedAccent);
    }

    void appsInOneColor()
    {
        QTemporaryDir dir;
        const QString share = dir.filePath(QStringLiteral("share")), home = dir.filePath(QStringLiteral("home"));
        const QString sys = share + QStringLiteral("/icons"), user = home + QStringLiteral("/icons");
        const QByteArray sign("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 48 48\"><rect width=\"48\" height=\"48\" rx=\"9\" fill=\"#7b3cff\"/>"
                              "<path d=\"M16 16h16v16h-16z\" fill=\"#fff\"/></svg>");
        const QByteArray plain("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 48 48\"><rect width=\"48\" height=\"48\" rx=\"9\" fill=\"#c03040\"/></svg>");
        for (const char *theme : {"/Raye", "/Raye-Dark"}) {
            put(sys + QLatin1String(theme) + QStringLiteral("/apps/scalable/files.svg"), sign);
            put(sys + QLatin1String(theme) + QStringLiteral("/apps/24/files.svg"), sign);
            QVERIFY(QFile::link(QStringLiteral("files.svg"), sys + QLatin1String(theme) + QStringLiteral("/apps/scalable/file-manager.svg")));
        }
        put(sys + QStringLiteral("/Raye/places/48/folder.svg"), sign);
        put(sys + QStringLiteral("/hicolor/scalable/apps/game.svg"), sign);
        put(sys + QStringLiteral("/hicolor/scalable/apps/blank.svg"), plain);
        put(sys + QStringLiteral("/hicolor/scalable/apps/own.svg"), sign);
        put(sys + QStringLiteral("/hicolor/scalable/apps/raye-eye.svg"), sign);
        const auto app = [&](const QString &where, const char *id, const QByteArray &rest) {
            put(where + QStringLiteral("/applications/") + QLatin1String(id), "[Desktop Entry]\nType=Application\n" + rest + "\n[Desktop Action x]\nIcon=wrong\n");
        };
        // the picture people see: Papirus comes before the app's own
        put(sys + QStringLiteral("/Papirus/64x64/apps/game.svg"), sign + "<!-- papirus -->");
        app(share, "files.desktop", "Icon=files");
        app(share, "game.desktop", "Icon=game");
        app(share, "blank.desktop", "Icon=blank");
        app(share, "own.desktop", "Icon=own");
        app(share, "none.desktop", "Icon=not-there");
        app(share, "path.desktop", "Icon=/usr/share/x.png");
        app(share, "up.desktop", "Icon=../../x");
        app(share, "logo.desktop", "Icon=raye-eye");
        app(share, "part.desktop", "Icon=part\nNoDisplay=true");
        app(share, "gone.desktop", "Icon=game2");
        app(home, "gone.desktop", "Icon=game2\nHidden=true");

        // kept out of Start by a file of Raye's: its window shows the icon
        const QString raye = dir.filePath(QStringLiteral("raye"));
        app(raye, "game.desktop", "Icon=other\nNoDisplay=true");

        const auto look = [&] { return appPictures(home, {raye, share}); };
        QStringList names;
        for (const AppPicture &a : look()) {
            names << a.name;
        }
        QCOMPARE(names, (QStringList{QStringLiteral("blank"), QStringLiteral("files"), QStringLiteral("game"), QStringLiteral("own"), QStringLiteral("file-manager")}));

        for (const AppPicture &a : look()) {
            QCOMPARE(a.file.contains(QLatin1String("/Papirus/")), a.name == QLatin1String("game"));
        }

        const QByteArray picture("<!-- raye-app-icon --><svg/>");
        put(user + QStringLiteral("/Raye/apps/24/own.svg"), picture);
        Overlay o(sys, user, dir.filePath(QStringLiteral("state")));
        // off: nothing is looked at and nothing is written
        QCOMPARE(o.update(QColor()), Overlay::Result::Unchanged);
        QVERIFY(!QFileInfo::exists(dir.filePath(QStringLiteral("state"))));

        QList<AppPicture> apps = look();
        QCOMPARE(o.update(QColor(), &apps, shippedAccent), Overlay::Result::Changed);
        QVERIFY(o.settle());
        const QByteArray night = get(user + QStringLiteral("/Raye-Dark/apps/24/files.svg")), day = get(user + QStringLiteral("/Raye/apps/24/files.svg"));
        QVERIFY(night.startsWith("<svg") && day.startsWith("<svg") && night != day);
        QCOMPARE(get(user + QStringLiteral("/Raye-Dark/apps/24/file-manager.svg")), night);
        QVERIFY(QFileInfo::exists(user + QStringLiteral("/Raye/apps/scalable/game.svg")));
        // no drawing: the app keeps its icon. A folder is not an app.
        QVERIFY(!QFileInfo::exists(user + QStringLiteral("/Raye/apps/24/blank.svg")));
        QVERIFY(!QFileInfo::exists(user + QStringLiteral("/Raye/places")));
        QCOMPARE(get(user + QStringLiteral("/Raye/apps/24/own.svg")), picture);

        // our own drawings are never drawn from: nothing to do the next time
        apps = look();
        QCOMPARE(o.update(QColor(), &apps, shippedAccent), Overlay::Result::Unchanged);
        // another accent, then an app that comes
        const QColor blue(0x26, 0x72, 0xD9);
        QCOMPARE(o.update(blue, &apps, blue), Overlay::Result::Changed);
        QVERIFY(o.settle());
        QVERIFY(get(user + QStringLiteral("/Raye-Dark/apps/24/files.svg")) != night);
        QCOMPARE(get(user + QStringLiteral("/Raye/places/48/folder.svg")), Recolour(blue).svg(sign));
        put(sys + QStringLiteral("/hicolor/48x48/apps/new.svg"), sign);
        app(home, "new.desktop", "Icon=new");
        apps = look();
        QCOMPARE(o.update(blue, &apps, blue), Overlay::Result::Changed);
        QVERIFY(o.settle());
        QVERIFY(QFileInfo::exists(user + QStringLiteral("/Raye/apps/24/new.svg")));

        // off again: Raye's icons in the accent, the rest gone, the person's picture there
        QCOMPARE(o.update(blue), Overlay::Result::Changed);
        QVERIFY(o.settle());
        QCOMPARE(get(user + QStringLiteral("/Raye/apps/24/files.svg")), Recolour(blue).svg(sign));
        QVERIFY(!QFileInfo::exists(user + QStringLiteral("/Raye/apps/24/new.svg")));
        QCOMPARE(o.update(QColor()), Overlay::Result::Changed);
        QVERIFY(o.settle());
        QVERIFY(!QFileInfo::exists(user + QStringLiteral("/Raye-Dark")));
        QCOMPARE(get(user + QStringLiteral("/Raye/apps/24/own.svg")), picture);
    }

    // --- dark icons and the outline ---

    void darkColours()
    {
        QImage four(4, 1, QImage::Format_ARGB32);
        four.setPixelColor(0, 0, Qt::white);
        four.setPixelColor(1, 0, QColor(0x7B, 0x3C, 0xFF));
        four.setPixelColor(2, 0, QColor(0xFF, 0xD0, 0x30));
        four.setPixelColor(3, 0, Qt::transparent);
        const QImage dark = darkened(four);
        // the sign stays light, a colour gets deeper and keeps its hue
        QVERIFY(dark.pixelColor(0, 0).lightnessF() > 0.85);
        QVERIFY(luminance(dark.pixelColor(1, 0)) < 0.5 * luminance(four.pixelColor(1, 0)));
        QVERIFY(std::abs(dark.pixelColor(1, 0).hslHue() - four.pixelColor(1, 0).hslHue()) < 6);
        // yellow turns to orange, not to olive
        QVERIFY(dark.pixelColor(2, 0).hslHue() < four.pixelColor(2, 0).hslHue());
        QCOMPARE(dark.pixelColor(3, 0).alpha(), 0);
    }

    void outlineRunsRoundTheIcon_data()
    {
        QTest::addColumn<int>("size");
        QTest::addColumn<bool>("thick");
        for (int size : {16, 22, 24, 32, 48, 128}) {
            QTest::addRow("%d thin", size) << size << false;
            QTest::addRow("%d thick", size) << size << true;
        }
    }
    void outlineRunsRoundTheIcon()
    {
        QFETCH(int, size);
        QFETCH(bool, thick);
        // a ring that fills its picture: a hole, and no room for a line
        QImage ring(256, 256, QImage::Format_ARGB32_Premultiplied);
        ring.fill(Qt::transparent);
        QPainter painter(&ring);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(Qt::blue);
        painter.drawEllipse(0, 0, 256, 256);
        painter.setCompositionMode(QPainter::CompositionMode_Clear);
        painter.drawEllipse(80, 80, 96, 96);
        painter.end();
        const QImage out = outlined(ring, size, thick, Qt::red);
        QCOMPARE(out.size(), QSize(2 * size, 2 * size));
        // from the left edge to the middle: red, then blue, then the empty hole
        int red = 0, blue = 0, redAfterBlue = 0;
        for (int x = 0; x < size; ++x) {
            const QColor c = out.pixelColor(x, size);
            if (c.alpha() < 128)
                continue;
            if (c.red() > c.blue()) {
                ++red;
                redAfterBlue += blue > 0;
            } else {
                ++blue;
            }
        }
        const double wanted = 2 * std::max(1.0, size / 32.0) * (thick ? 2 : 1);
        QVERIFY2(std::abs(red - wanted) <= 1.0, qPrintable(QString::number(red)));
        QVERIFY(blue > 0);
        QCOMPARE(redAfterBlue, 0);
        QCOMPARE(out.pixelColor(size, size).alpha(), 0);
        // nothing is cut off at the edge
        for (int i = 0; i < 2 * size; ++i) {
            for (const QPoint p : {QPoint(i, 0), QPoint(0, i), QPoint(i, 2 * size - 1), QPoint(2 * size - 1, i)})
                QVERIFY(out.pixelColor(p).alpha() < 200);
        }
    }

    void shadowIsNotOutlined()
    {
        QImage icon(256, 256, QImage::Format_ARGB32_Premultiplied);
        icon.fill(Qt::transparent);
        QPainter painter(&icon);
        painter.fillRect(60, 60, 136, 176, QColor(0, 0, 0, 80));
        painter.fillRect(60, 60, 136, 136, Qt::blue);
        painter.end();
        const QImage out = outlined(icon, 48, false, Qt::red);
        int rows = 0;
        for (int y = 0; y < out.height(); ++y)
            rows += out.pixelColor(48, y).alpha() > 40;
        QVERIFY2(std::abs(rows - (136 * 96 / 256 + 6)) <= 2, qPrintable(QString::number(rows)));
        QVERIFY(outlined(QImage(256, 256, QImage::Format_Invalid), 48, false, Qt::red).isNull());
    }

    void automaticLine()
    {
        const QColor accent(0x26, 0x72, 0xD9);
        QCOMPARE(lineColor(Style::Line::Automatic, accent, true), QColor(Qt::white));
        QVERIFY(luminance(lineColor(Style::Line::Automatic, accent, false)) < 0.02);
        QCOMPARE(lineColor(Style::Line::Accent, accent, true), paintFor(accent, true).line);
        QCOMPARE(lineColor(Style::Line::White, accent, false), QColor(Qt::white));
        QVERIFY(luminance(lineColor(Style::Line::Black, accent, true)) < 0.02);
    }

    void stylesReachEveryIcon()
    {
        QTemporaryDir dir;
        const QString sys = dir.filePath(QStringLiteral("icons")), user = dir.filePath(QStringLiteral("user"));
        const QByteArray sign("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 48 48\"><rect x=\"4\" y=\"4\" width=\"40\" height=\"40\" fill=\"#7b3cff\"/></svg>");
        const QByteArray other("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 48 48\"><circle cx=\"24\" cy=\"24\" r=\"20\" fill=\"#e07020\"/></svg>");
        const QByteArray lines("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 16 16\"><style id=\"current-color-scheme\"/><path d=\"M2 2h9\"/></svg>");
        for (const char *theme : {"/Raye", "/Raye-Dark"}) {
            const QString t = sys + QLatin1String(theme);
            put(t + QStringLiteral("/apps/scalable/files.svg"), sign);
            put(t + QStringLiteral("/apps/24/files.svg"), sign);
            // as shipped: the one of the night is a link to the one of the day
            QVERIFY(QDir().mkpath(t + QStringLiteral("/places/48")));
            if (qstrcmp(theme, "/Raye") == 0)
                put(t + QStringLiteral("/places/48/folder.svg"), sign);
            else
                QVERIFY(QFile::link(QStringLiteral("../../../Raye/places/48/folder.svg"), t + QStringLiteral("/places/48/folder.svg")));
            put(t + QStringLiteral("/places/16/folder.svg"), lines);
            // the name a folder has in Files and on the desktop
            QVERIFY(QDir().mkpath(t + QStringLiteral("/mimetypes/48")));
            QVERIFY(QFile::link(QStringLiteral("../../places/48/folder.svg"), t + QStringLiteral("/mimetypes/48/inode-directory.svg")));
        }
        put(sys + QStringLiteral("/hicolor/scalable/apps/game.svg"), other);
        const QList<AppPicture> apps{{QStringLiteral("files"), QFileInfo(sys + QStringLiteral("/Raye/apps/scalable/files.svg")).canonicalFilePath()},
                                     {QStringLiteral("game"), QFileInfo(sys + QStringLiteral("/hicolor/scalable/apps/game.svg")).canonicalFilePath()}};
        const auto file = [&user](const char *name) -> QString { return user + QLatin1Char('/') + QLatin1String(name); };
        Overlay o(sys, user, dir.filePath(QStringLiteral("state")));
        const auto use = [&](Style style, const QColor &accent = QColor()) {
            const auto result = o.update(accent, &apps, accent.isValid() ? accent : shippedAccent, style);
            return result == Overlay::Result::Changed && o.settle();
        };

        // dark without a line: the same for night and day
        QVERIFY(use({Style::Colors::Dark}));
        for (const char *name : {"Raye/apps/24/files.svg", "Raye/apps/scalable/game.svg", "Raye/places/48/folder.svg", "Raye/mimetypes/48/inode-directory.svg"}) {
            const QByteArray day = get(file(name));
            QVERIFY2(day.startsWith("<svg") && day.contains("data:image/png"), name);
            QCOMPARE(day, get(file(name).replace(QStringLiteral("/Raye/"), QStringLiteral("/Raye-Dark/"))));
        }
        // drawn when it is shown: it stays as it is
        QVERIFY(!QFileInfo::exists(file("Raye/places/16/folder.svg")));
        const QByteArray dark = get(file("Raye/apps/24/files.svg"));

        // the automatic line is another one at night
        const Style line{Style::Colors::Dark, Style::Outline::Thin};
        QVERIFY(use(line));
        QCOMPARE(o.update(QColor(), &apps, shippedAccent, line), Overlay::Result::Unchanged);
        const QByteArray lined = get(file("Raye/apps/24/files.svg"));
        QVERIFY(lined != dark && lined != get(file("Raye-Dark/apps/24/files.svg")));
        QVERIFY(get(file("Raye/places/48/folder.svg")) != get(file("Raye-Dark/places/48/folder.svg")));
        QCOMPARE(get(file("Raye/mimetypes/48/inode-directory.svg")), get(file("Raye/places/48/folder.svg")));
        QCOMPARE(get(file("Raye-Dark/mimetypes/48/inode-directory.svg")), get(file("Raye-Dark/places/48/folder.svg")));

        // each choice draws again, and the accent of the person is in the icon
        QVERIFY(use({Style::Colors::Normal, Style::Outline::Thick, Style::Line::White}));
        const QByteArray violet = get(file("Raye/apps/24/files.svg"));
        QVERIFY(use({Style::Colors::Normal, Style::Outline::Thick, Style::Line::White}, QColor(0x1A, 0x9C, 0x4B)));
        QVERIFY(get(file("Raye/apps/24/files.svg")) != violet);
        // folders are not drawn in one colour: theirs go
        o.update(QColor(), &apps, shippedAccent, {Style::Colors::One});
        QVERIFY(o.settle());
        QVERIFY(!QFileInfo::exists(file("Raye/places/48/folder.svg")));
        QVERIFY(use(line));

        // back to normal: nothing of ours is left
        QCOMPARE(o.update(QColor()), Overlay::Result::Changed);
        QVERIFY(o.settle());
        QVERIFY(!QFileInfo::exists(file("Raye")) && !QFileInfo::exists(file("Raye-Dark")));
    }

    void outlineOfOneColour()
    {
        QImage tile(256, 256, QImage::Format_ARGB32);
        tile.fill(QColor(0x20, 0x60, 0xC0));
        QPainter(&tile).fillRect(80, 80, 96, 96, Qt::white);
        const OneColor drawing(tile);
        QVERIFY(drawing.tile());
        const QList<Paint> paint{{Qt::red, Qt::white}};
        const auto red = [](const QImage &image) {
            int n = 0;
            for (int x = 0; x < image.width() / 2; ++x)
                n += image.pixelColor(x, image.height() / 2).alpha() > 128 && image.pixelColor(x, image.height() / 2).green() < 128;
            return n;
        };
        QVERIFY(red(drawing.draw(48, paint, true).first()) > red(drawing.draw(48, paint).first()));
    }

    // the icons Raye ships, in a style: how long, how large
    void shippedIconsInAStyle()
    {
        QTemporaryDir dir;
        const QString user = dir.filePath(QStringLiteral("user")), icons = QStringLiteral(RAYE_ICONS_DIR);
        QList<AppPicture> apps;
        const QFileInfoList files = QDir(icons + QStringLiteral("/Raye/apps/scalable")).entryInfoList({QStringLiteral("*.svg")}, QDir::Files);
        for (const QFileInfo &f : files)
            apps << AppPicture{f.completeBaseName(), f.canonicalFilePath()};
        Overlay o(icons, user, dir.filePath(QStringLiteral("state")));
        QElapsedTimer timer;
        timer.start();
        QCOMPARE(o.update(QColor(), &apps, shippedAccent, {Style::Colors::Dark, Style::Outline::Thin}), Overlay::Result::Changed);
        const qint64 took = timer.elapsed();
        qint64 bytes = 0;
        int count = 0;
        for (QDirIterator it(user, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories); it.hasNext();) {
            it.next();
            bytes += it.fileInfo().size();
            ++count;
        }
        qInfo("dark with a line: %lld app names, %d pictures, %lld KiB, %lld ms", qlonglong(apps.size()), count, bytes / 1024, took);
        for (const char *name : {"places/48/user-trash-full.svg", "places/scalable/folder.svg", "mimetypes/scalable/inode-directory.svg"})
            QVERIFY2(QFileInfo::exists(user + QStringLiteral("/Raye/") + QLatin1String(name)), name);
        QVERIFY(count > 0 && bytes / count < 64 * 1024);
    }

    // the icons Raye ships: how many change and how long one accent takes
    void shippedIcons()
    {
        QTemporaryDir dir;
        const QString user = dir.filePath(QStringLiteral("user"));
        Overlay o(QStringLiteral(RAYE_ICONS_DIR), user, dir.filePath(QStringLiteral("state")));
        QElapsedTimer timer;
        timer.start();
        QCOMPARE(o.update(QColor(0x1A, 0x9C, 0x4B)), Overlay::Result::Changed);
        const qint64 first = timer.elapsed();
        QCOMPARE(o.update(QColor(0x1A, 0x9C, 0x4B)), Overlay::Result::Changed); // not noted yet
        QVERIFY(o.settle());
        timer.restart();
        QCOMPARE(o.update(QColor(0x1A, 0x9C, 0x4B)), Overlay::Result::Unchanged);
        qInfo("one accent: %lld ms, nothing to do: %lld ms", first, timer.elapsed());
        int count = 0;
        for (QDirIterator it(user, QDir::Files | QDir::System, QDirIterator::Subdirectories); it.hasNext(); it.next()) {
            ++count;
        }
        qInfo("%d icons", count);
        QVERIFY(count > 300);
        // the small folders are line icons and take the accent from the palette
        QVERIFY(!QFileInfo::exists(user + QStringLiteral("/Raye/places/16/folder.svg")));
        for (const char *name : {"places/48/folder.svg", "apps/48/org.raye.files.svg", "apps/48/org.raye.store.svg"}) {
            const QByteArray svg = get(user + QStringLiteral("/Raye/") + QLatin1String(name)).toLower();
            QVERIFY2(!svg.contains("#7b3cff") && !svg.contains("#9a70ff") && svg != "missing", name);
        }
    }
};

QTEST_MAIN(AccentIconsTest)
#include "tst_accenticons.moc"
