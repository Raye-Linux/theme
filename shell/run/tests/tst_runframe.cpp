// The frame of the Run box: there only in the looks that have one, the
// window's part left untouched, and the close button where it is painted.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "runframe.h"

#include <QImage>
#include <QPainter>
#include <QTest>

class TestRunFrame : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void onlyInFramedLooks();
    void paints_data();
    void paints();
};

void TestRunFrame::onlyInFramedLooks()
{
    RunFrame frame;
    for (const char *look : {"windows11", "windows10", ""}) {
        frame.setLook(QString::fromLatin1(look));
        QVERIFY(!frame.framed());
        QCOMPARE(frame.side(), 0.0);
        QCOMPARE(frame.bar(), 0.0);
        QVERIFY(frame.closeRect().isEmpty());
    }
}

void TestRunFrame::paints_data()
{
    QTest::addColumn<QString>("look");
    QTest::addColumn<bool>("night");
    for (const char *look : {"windows7", "retro"}) {
        QTest::addRow("%s day", look) << QString::fromLatin1(look) << false;
        QTest::addRow("%s night", look) << QString::fromLatin1(look) << true;
    }
}

void TestRunFrame::paints()
{
    QFETCH(QString, look);
    QFETCH(bool, night);
    const int margin = 16;
    RunFrame frame;
    frame.setSize(QSizeF(460, 250));
    frame.setProperty("shadowMargin", margin);
    frame.setProperty("night", night);
    frame.setProperty("title", QStringLiteral("Run"));
    frame.setLook(look);
    QVERIFY(frame.framed());

    QImage image(460, 250, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    frame.paint(&painter);
    painter.end();

    // the window's part stays empty, up to the frame on every side
    const QRect client(QPoint(margin + int(frame.side()), margin + int(frame.bar())),
                       QPoint(459 - margin - int(frame.side()), 249 - margin - int(frame.side())));
    for (const QPoint &corner : {client.topLeft(), client.topRight(), client.bottomLeft(), client.bottomRight(), client.center()})
        QCOMPARE(qAlpha(image.pixel(corner)), 0);
    QVERIFY(qAlpha(image.pixel(client.left() - 2, client.center().y())) > 0);
    QVERIFY(qAlpha(image.pixel(client.center().x(), client.bottom() + 2)) > 0);

    // a red button inside the title bar, with a sign in its middle
    const QRectF close = frame.closeRect();
    QVERIFY(close.top() >= margin && close.bottom() <= client.top());
    QVERIFY(close.right() <= 460 - margin - frame.side() + 1);
    const QColor face = image.pixelColor(int(close.left()) + 3, int(close.center().y()) + 4);
    QVERIFY2(face.red() > face.blue() + 40, qPrintable(face.name()));
    QVERIFY(image.pixelColor(int(close.center().x()), int(close.center().y())).lightness() > face.lightness());

    // the shadow is soft and ends before the edge of the window
    QVERIFY(qAlpha(image.pixel(230, margin - 2)) > qAlpha(image.pixel(230, 2)));
}

QTEST_MAIN(TestRunFrame)
#include "tst_runframe.moc"
