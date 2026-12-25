/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

// A look that is only a file: its name, the look it is like, and the flat
// window frame it asks for.

#include "../../../looks/lookfile.h"
#include "rayeflat.h"

#include <QDir>
#include <QImage>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QTest>

using namespace Raye;

class TestRayeFlat : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void names();
    void inherits();
    void frames();
    void colors();
    void paints();
    void blocks();
    void halfWritten();

private:
    void write(const QString &id, const QByteArray &text);
    QTemporaryDir m_dir;
};

void TestRayeFlat::write(const QString &id, const QByteArray &text)
{
    const QString folder = m_dir.path() + QLatin1String("/raye/looks/") + id;
    QVERIFY(QDir().mkpath(folder));
    QFile file(folder + QLatin1String("/look.json"));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(text);
}

void TestRayeFlat::initTestCase()
{
    qputenv("XDG_DATA_HOME", m_dir.path().toUtf8());
    qputenv("XDG_DATA_DIRS", RAYE_SHARE_DIR);
    write(QStringLiteral("plain"), R"({"like":"windows10","wallpaper":"X","values":{"a":1,"accent":"#102030","frame":{"width":5}},"day":{"menuFill":"#111111"}})");
    write(QStringLiteral("odd"), R"({"like":"blocks"})");
    write(QStringLiteral("huge"), R"({"values":{"frame":{"width":900,"titleHeight":2}}})");
    write(QStringLiteral("likeglass"), R"({"like":"windows7","values":{"frame":{"width":5}}})");
    write(QStringLiteral("likeretro"), R"({"like":"retro","values":{"frame":{"width":5}}})");
}

void TestRayeFlat::names()
{
    using RayeLook::normalize;
    QCOMPARE(normalize(QStringLiteral(" Win10 ")), QStringLiteral("windows10"));
    QCOMPARE(normalize(QStringLiteral("7")), QStringLiteral("windows7"));
    QCOMPARE(normalize(QStringLiteral("retro")), QStringLiteral("retro"));
    QCOMPARE(normalize(QStringLiteral("plain")), QStringLiteral("plain"));
    // no file, or a path instead of a word
    for (const char *bad : {"", "nothing", "../looks/plain", "plain/", "pl ain", "9plain"}) {
        QCOMPARE(normalize(QLatin1String(bad)), QStringLiteral("windows11"));
    }
    QCOMPARE(RayeLook::base(QStringLiteral("plain")), QStringLiteral("windows10"));
    QCOMPARE(RayeLook::base(QStringLiteral("windows7")), QStringLiteral("windows7"));
    // like a look that is not one of the four: the default layout
    QCOMPARE(RayeLook::base(QStringLiteral("odd")), QStringLiteral("windows11"));
}

void TestRayeFlat::inherits()
{
    const QJsonObject under = RayeLook::read(QStringLiteral("windows10"));
    const QJsonObject look = RayeLook::read(QStringLiteral("plain"));
    const QLatin1String values("values"), day("day"), night("night");
    QCOMPARE(look.value(values).toObject().value(QLatin1String("a")).toInt(), 1);
    QVERIFY(look.value(values).toObject().value(QLatin1String("tabsOnTop")).toBool());
    QCOMPARE(look.value(QLatin1String("wallpaper")).toString(), QStringLiteral("X"));
    QCOMPARE(look.value(day).toObject().value(QLatin1String("menuFill")).toString(), QStringLiteral("#111111"));
    QCOMPARE(look.value(day).toObject().value(QLatin1String("menuBorder")), under.value(day).toObject().value(QLatin1String("menuBorder")));
    QCOMPARE(look.value(night), under.value(night));
    QVERIFY(RayeLook::read(QStringLiteral("windows11")).isEmpty());
}

void TestRayeFlat::frames()
{
    for (const char *id : {"windows11", "windows10", "windows7", "retro"}) {
        QVERIFY2(!Flat::read(QLatin1String(id), false).isValid(), id);
    }
    // Glass and Retro have a frame of their own: never two at once
    for (const char *id : {"likeglass", "likeretro"}) {
        QVERIFY2(!Flat::read(QLatin1String(id), false).isValid(), id);
    }
    const Flat::Frame frame = Flat::read(QStringLiteral("plain"), false);
    QCOMPARE(frame.width, 5);
    QCOMPARE(frame.titleHeight, 32);
    QCOMPARE(frame.accent, QColor(0x10, 0x20, 0x30));
    QVERIFY(!Flat::read(QStringLiteral("plain"), true).accent.isValid());
    const Flat::Frame huge = Flat::read(QStringLiteral("huge"), false);
    QCOMPARE(huge.width, 16);
    QCOMPARE(huge.titleHeight, 24);
}

void TestRayeFlat::colors()
{
    const Flat::Frame frame = Flat::read(QStringLiteral("plain"), false);
    // the look's accent stands in for Raye's own, never for a chosen one
    QCOMPARE(Flat::color(frame, false, true, QColor(0x7B, 0x3C, 0xFF)), QColor(0x10, 0x20, 0x30));
    QCOMPARE(Flat::color(frame, false, true, QColor(Qt::red)), QColor(Qt::red));
    QVERIFY(Flat::color(frame, false, false, QColor(Qt::red)) != Flat::color(frame, true, false, QColor(Qt::red)));
    QCOMPARE(Flat::ink(QColor(Qt::black)), QColor(Qt::white));
    QCOMPARE(Flat::ink(QColor(0xF5, 0xD0, 0x60)), QColor(0x17, 0x15, 0x1C));
}

void TestRayeFlat::paints()
{
    QImage image(100, 80, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    Flat::paint(&painter, QRectF(0, 0, 100, 80), QRectF(7, 32, 86, 41), QColor(Qt::red));
    painter.end();
    for (const QPoint &p : {QPoint(0, 0), QPoint(50, 31), QPoint(6, 50), QPoint(93, 50), QPoint(50, 79)}) {
        QCOMPARE(image.pixelColor(p), QColor(Qt::red));
    }
    for (const QPoint &p : {QPoint(7, 32), QPoint(92, 72), QPoint(50, 50)}) {
        QCOMPARE(image.pixelColor(p).alpha(), 0);
    }
}

void TestRayeFlat::blocks()
{
    const QString id = QStringLiteral("blocks");
    QCOMPARE(RayeLook::base(id), QStringLiteral("windows10"));
    const Flat::Frame frame = Flat::read(id, false);
    QVERIFY(frame.isValid());
    const QJsonArray faces = RayeLook::read(id).value(QLatin1String("values")).toObject().value(QLatin1String("tileFaces")).toArray();
    QVERIFY(!faces.isEmpty());
    // the names on the tiles are white
    for (const QJsonValue &face : faces) {
        QCOMPARE(Flat::ink(QColor(face.toString())), QColor(Qt::white));
    }
}

// read while it is being written: the next reading gets it right
void TestRayeFlat::halfWritten()
{
    const QString id = QStringLiteral("late");
    write(id, R"({"like":"wind)");
    QCOMPARE(RayeLook::base(id), QStringLiteral("windows11"));
    write(id, R"({"like":"windows10"})");
    QCOMPARE(RayeLook::base(id), QStringLiteral("windows10"));
}

QTEST_GUILESS_MAIN(TestRayeFlat)
#include "tst_rayeflat.moc"
