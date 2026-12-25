// SPDX-License-Identifier: GPL-3.0-or-later
#include "iconcontrast.h"

#include <QPainter>
#include <QSignalSpy>
#include <QTest>

class IconContrastTest : public QObject
{
    Q_OBJECT

    // a sign of one colour on a tile of another; no tile when it is not valid
    static QVariant icon(const QColor &tile, const QColor &sign)
    {
        QPixmap map(64, 64);
        map.fill(Qt::transparent);
        QPainter painter(&map);
        if (tile.isValid())
            painter.fillRect(4, 4, 56, 56, tile);
        painter.fillRect(20, 20, 24, 24, sign);
        painter.end();
        return QVariant::fromValue(QIcon(map));
    }

private Q_SLOTS:
    void lost_data()
    {
        QTest::addColumn<QVariant>("source");
        QTest::addColumn<bool>("day");
        QTest::addColumn<bool>("night");
        QTest::newRow("dark blue mark") << icon({}, "#1d4fb8") << true << true;
        QTest::newRow("only seen on the light end") << icon({}, "#0d3f8c") << true << true;
        QTest::newRow("white sign on a blue tile") << icon("#3f6fd8", Qt::white) << false << false;
        QTest::newRow("orange") << icon({}, "#ffb020") << false << false;
        // app icons in one color: lines with nothing behind them
        QTest::newRow("dark lines") << icon({}, "#16141c") << true << true;
        QTest::newRow("white lines") << icon({}, Qt::white) << false << false;
        QTest::newRow("nothing drawn") << QVariant::fromValue(QIcon()) << false << false;
        QTest::newRow("unknown name") << QVariant(QStringLiteral("no-such-icon")) << false << false;
    }
    void lost()
    {
        QFETCH(QVariant, source);
        QFETCH(bool, day);
        QFETCH(bool, night);
        QCOMPARE(IconContrast::lost(source, QColor("#3a78e6"), QColor("#1f57cc")), day);
        QCOMPARE(IconContrast::lost(source, QColor("#2a56a4"), QColor("#1b3c7c")), night);
    }

    void looksAgainWhenTheIconsChange()
    {
        IconContrast contrast;
        QSignalSpy told(&contrast, &IconContrast::revisionChanged);
        // told once for each kind of icon: one look is enough
        for (int kind = 0; kind < 6; ++kind)
            QVERIFY(QMetaObject::invokeMethod(&contrast, "iconsChanged"));
        QVERIFY(told.wait());
        QVERIFY(!told.wait(600));
        QCOMPARE(told.count(), 1);
        QCOMPARE(contrast.revision(), 1);
    }
};

QTEST_MAIN(IconContrastTest)
#include "tst_iconcontrast.moc"
