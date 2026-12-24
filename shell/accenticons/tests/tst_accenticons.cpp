/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "lookaccent.h"
#include "overlay.h"
#include "recolour.h"

#include <QDir>
#include <QElapsedTimer>
#include <QDirIterator>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>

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

QTEST_GUILESS_MAIN(AccentIconsTest)
#include "tst_accenticons.moc"
