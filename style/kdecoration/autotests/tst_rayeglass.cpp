/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

// The glass window frame of the Windows 7 look: translucent with a sheen,
// and a plain version that is fully opaque.

#include "rayeglass.h"

#include <QImage>
#include <QPainter>
#include <QTest>

#include <cmath>

using namespace Raye::Glass;

namespace
{
const QColor accent(0x7B, 0x3C, 0xFF);
const QRectF frame(0, 0, 240, 160);
const QRectF client(FrameWidth, TitleBarHeight, 240 - 2 * FrameWidth, 160 - TitleBarHeight - FrameWidth);

QImage render(const Spec &spec)
{
    QImage image(frame.size().toSize(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    paintFrame(&painter, frame, client, CornerRadius, spec);
    painter.end();
    return image;
}

// a point in the left side of the frame, away from every edge line
const QPoint side(4, 100);
}

class GlassTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void glassLetsTheBlurThrough()
    {
        const Spec spec = specFor(false, true, false, accent);
        QVERIFY(spec.translucent);
        QVERIFY(spec.tint.alpha() > 0 && spec.tint.alpha() < 255);
        const QImage image = render(spec);
        const int alpha = image.pixelColor(side).alpha();
        QVERIFY2(alpha > 0 && alpha < 255, qPrintable(QString::number(alpha)));
    }

    void plainIsOpaque()
    {
        for (bool dark : {false, true}) {
            for (bool active : {false, true}) {
                const Spec spec = specFor(dark, active, true, accent);
                QVERIFY(!spec.translucent);
                QCOMPARE(spec.tint.alpha(), 255);
                QVERIFY(!spec.sheen.isValid());
                const QImage image = render(spec);
                QCOMPARE(image.pixelColor(side).alpha(), 255);
                // the title bar too, between the edge lines
                QCOMPARE(image.pixelColor(120, 15).alpha(), 255);
            }
        }
    }

    void theWindowIsLeftAlone()
    {
        for (bool plain : {false, true}) {
            const QImage image = render(specFor(false, true, plain, accent));
            QCOMPARE(image.pixelColor(client.center().toPoint()).alpha(), 0);
            QCOMPARE(image.pixelColor(client.topLeft().toPoint()).alpha(), 0);
            QCOMPARE(image.pixelColor(client.bottomRight().toPoint() - QPoint(1, 1)).alpha(), 0);
        }
    }

    void aWindowWithItsOwnTitleBarHasOnlyTheEdgeLinesOnTop()
    {
        const Spec spec = specFor(false, true, true, accent);
        const auto paint = [&spec](const QRectF &window) {
            QImage image(frame.size().toSize(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            paintFrame(&painter, frame, window, CornerRadius, spec);
            return image;
        };
        const QImage usual = paint(client);
        const QImage own = paint(client.adjusted(0, 2 - TitleBarHeight, 0, 0));
        // the same two lines, nothing below them, no second pair
        for (int x : {40, 120, 200}) {
            QCOMPARE(own.pixelColor(x, 0), usual.pixelColor(x, 0));
            QCOMPARE(own.pixelColor(x, 1), usual.pixelColor(x, 1));
            QCOMPARE(own.pixelColor(x, 2).alpha(), 0);
        }
        // the lines beside the window go up to them
        for (int y : {3, 10, 100}) {
            QVERIFY(own.pixelColor(FrameWidth - 1, y).lightnessF() < own.pixelColor(side.x(), y).lightnessF() - 0.1);
        }
    }

    void cornersAreRound()
    {
        const QImage image = render(specFor(false, true, true, accent));
        QCOMPARE(image.pixelColor(0, 0).alpha(), 0);
        QCOMPARE(image.pixelColor(239, 0).alpha(), 0);
        QCOMPARE(image.pixelColor(0, 159).alpha(), 0);
        QCOMPARE(image.pixelColor(239, 159).alpha(), 0);
    }

    void glassHasASheenAndPlainHasNot()
    {
        // along one row of the title bar: glass changes from left to right, plain does not
        const QImage glass = render(specFor(false, true, false, accent));
        const QImage plain = render(specFor(false, true, true, accent));
        QVERIFY(glass.pixelColor(12, 15) != glass.pixelColor(200, 15));
        QCOMPARE(plain.pixelColor(12, 15), plain.pixelColor(200, 15));
    }

    void theWindowInUseIsStronger()
    {
        QVERIFY(specFor(false, true, false, accent).tint.alpha() > specFor(false, false, false, accent).tint.alpha());
        QVERIFY(specFor(false, true, true, accent).tint != specFor(false, false, true, accent).tint);
        QVERIFY(specFor(false, true, false, accent).outerEdge.alpha() > specFor(false, false, false, accent).outerEdge.alpha());
    }

    void nightIsDarkerThanDay()
    {
        for (bool plain : {false, true}) {
            QVERIFY(specFor(true, true, plain, accent).tint.lightnessF() < specFor(false, true, plain, accent).tint.lightnessF());
        }
        QVERIFY(captionColor(true).lightnessF() > 0.8);
        QVERIFY(captionColor(false).lightnessF() < 0.2);
        QVERIFY(captionGlow(true).lightnessF() < captionGlow(false).lightnessF());
    }

    void theAccentColoursTheGlass()
    {
        const QColor red(0xE0, 0x20, 0x20);
        const QColor green(0x20, 0xC0, 0x40);
        QVERIFY(specFor(false, true, false, red).tint.red() > specFor(false, true, false, green).tint.red());
        QVERIFY(specFor(false, true, true, green).tint.green() > specFor(false, true, true, red).tint.green());
        // no accent: the glass keeps its own colour
        QVERIFY(specFor(false, true, false, QColor()).tint.isValid());
    }

    void theOuterEdgeIsALine()
    {
        const QImage image = render(specFor(false, true, false, accent));
        // the middle of the top edge is darker than the glass under it
        QVERIFY(image.pixelColor(120, 0).alpha() > image.pixelColor(120, 12).alpha());
    }

    // KWin paints the sides turned by 90 degrees: every line stays where it is
    void theLinesMeetWhenTheSidesArePaintedTurned()
    {
        for (const qreal scale : {1.0, 1.25, 1.5, 2.0}) {
            const Spec spec = specFor(true, true, true, accent);
            const QSize pixels = (frame.size() * scale).toSize();
            const auto snapped = [scale](qreal value) {
                return std::round(value * scale) / scale;
            };
            const QRectF window(snapped(8), snapped(30), frame.width() - 2 * snapped(8), frame.height() - snapped(30) - snapped(8));
            QImage straight(pixels, QImage::Format_ARGB32_Premultiplied);
            straight.fill(Qt::transparent);
            {
                QPainter painter(&straight);
                painter.scale(scale, scale);
                paintFrame(&painter, frame, window, CornerRadius, spec, scale);
            }
            QImage turned(pixels.transposed(), QImage::Format_ARGB32_Premultiplied);
            turned.fill(Qt::transparent);
            {
                QPainter painter(&turned);
                painter.translate(0, pixels.width());
                painter.rotate(-90);
                painter.scale(scale, scale);
                paintFrame(&painter, frame, window, CornerRadius, spec, scale);
            }
            const QImage back = turned.transformed(QTransform().rotate(90));
            QCOMPARE(back.size(), straight.size());
            // one row across both sides of the frame
            const int y = pixels.height() / 2;
            for (int x = 0; x < pixels.width(); ++x) {
                const QColor a = straight.pixelColor(x, y);
                const QColor b = back.pixelColor(x, y);
                QVERIFY2(qAbs(a.lightness() - b.lightness()) <= 3 && qAbs(a.alpha() - b.alpha()) <= 3,
                         qPrintable(QStringLiteral("scale %1, x %2: %3 and %4").arg(scale).arg(x).arg(a.name(QColor::HexArgb), b.name(QColor::HexArgb))));
            }
            // and the light line under the title bar ends with the one at the side
            const int line = qRound(hairline(scale) * scale);
            const int right = qRound(window.right() * scale) + line;
            const int above = qRound(window.top() * scale) - 2 * line;
            QVERIFY(qAbs(straight.pixelColor(right, above + 5 * line).lightness() - straight.pixelColor(right, above).lightness()) <= 3);
            QVERIFY(straight.pixelColor(right + line, above) != straight.pixelColor(right, above));
        }
    }

    void noLineAtTheEdgeOfTheScreen()
    {
        QImage image(frame.size().toSize(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        paintFrame(&painter, frame, frame.adjusted(0, TitleBarHeight, 0, 0), 0, specFor(true, true, false, QColor()), 1.0, Qt::Edges());
        painter.end();
        QVERIFY(qAbs(image.pixelColor(120, 0).lightness() - image.pixelColor(120, 3).lightness()) <= 3);
    }

    void theSignsAreBoldAndCentred()
    {
        const QRectF button(10, 2, ButtonWidth, ButtonHeight);
        for (const qreal scale : {1.0, 1.5}) {
            for (const Sign sign : {Sign::Maximize, Sign::Restore, Sign::Close}) {
                const QRectF box = signShape(sign, button, 1.0, scale).boundingRect();
                QVERIFY(QLineF(box.center(), button.center()).length() <= 1.5);
                QVERIFY(box.width() >= 10 && box.width() <= 14);
            }
        }
        QVERIFY(signShape(Sign::Restore, button, 1.0, 1.0) != signShape(Sign::Maximize, button, 1.0, 1.0));
    }

    void captionButtons()
    {
        const QRectF button(10, 0, CloseButtonWidth, ButtonHeight);
        auto face = [&](bool close, bool hovered, bool pressed, bool active, bool plain) {
            QImage image(70, 30, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            paintButton(&painter, button, close, hovered, pressed, active, plain);
            painter.end();
            return image;
        };
        // Close is red in the window in use, and not in the others until the pointer is on it
        const QColor red = face(true, false, false, true, false).pixelColor(30, 14);
        QVERIFY(red.red() > 150 && red.green() < 110 && red.blue() < 110);
        const QColor quiet = face(true, false, false, false, true).pixelColor(30, 14);
        QVERIFY(qAbs(quiet.red() - quiet.blue()) < 60);
        const QColor woken = face(true, true, false, false, true).pixelColor(30, 14);
        QVERIFY(woken.red() > woken.blue() + 60);
        // hovered and pressed differ from rest
        QVERIFY(face(false, true, false, true, false) != face(false, false, false, true, false));
        QVERIFY(face(false, false, true, true, false) != face(false, false, false, true, false));
        QVERIFY(face(false, false, true, true, false) != face(false, true, false, true, false));
        // glass faces let the frame through, plain ones do not
        QVERIFY(face(false, false, false, true, false).pixelColor(30, 14).alpha() < 255);
        QCOMPARE(face(false, false, false, true, true).pixelColor(30, 14).alpha(), 255);
        QCOMPARE(face(false, false, false, true, true).pixelColor(30, 4).alpha(), 255);
        // nothing outside the button
        QCOMPARE(face(true, true, false, true, false).pixelColor(5, 10).alpha(), 0);
        QCOMPARE(face(true, true, false, true, false).pixelColor(30, 25).alpha(), 0);
        QVERIFY(buttonGlyph(true).alpha() > buttonGlyph(false).alpha());
        // plain: a pale face with dark ink by day, a dark face with white ink by night
        QImage nightFace(70, 30, QImage::Format_ARGB32_Premultiplied);
        nightFace.fill(Qt::transparent);
        QPainter nightPainter(&nightFace);
        paintButton(&nightPainter, button, false, false, false, true, true, true);
        nightPainter.end();
        QCOMPARE(nightFace.pixelColor(30, 14).alpha(), 255);
        QVERIFY(nightFace.pixelColor(30, 14).lightnessF() < 0.4);
        QVERIFY(face(false, false, false, true, true).pixelColor(30, 14).lightnessF() > 0.7);
        QVERIFY(buttonGlyph(true, true).lightnessF() < 0.3);
        QVERIFY(buttonGlyph(true, false).lightnessF() > 0.9);
    }

    void theButtonRowIsRoundAtTheBottomOnly()
    {
        const QRectF row(100, 0, 2 * ButtonWidth + CloseButtonWidth, ButtonHeight);
        const QPainterPath shape = buttonsShape(row, ButtonsRadius);
        QVERIFY(shape.contains(QPointF(100.5, 0.5)));
        QVERIFY(shape.contains(QPointF(row.right() - 0.5, 0.5)));
        QVERIFY(!shape.contains(QPointF(100.5, ButtonHeight - 0.5)));
        QVERIFY(!shape.contains(QPointF(row.right() - 0.5, ButtonHeight - 0.5)));
        QVERIFY(shape.contains(row.center()));
    }

    void theShapeIsTheFrameWithoutTheWindow()
    {
        const QPainterPath shape = frameShape(frame, client, CornerRadius);
        QVERIFY(shape.contains(QPointF(4, 100)));
        QVERIFY(shape.contains(QPointF(120, 15)));
        QVERIFY(!shape.contains(client.center()));
        QVERIFY(!shape.contains(QPointF(0.5, 0.5)));
    }
};

QTEST_MAIN(GlassTest)
#include "tst_rayeglass.moc"
