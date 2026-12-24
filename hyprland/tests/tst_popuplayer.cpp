// The Plasma dialogs of the shell become layer surfaces at their place;
// the other windows are left alone.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "popuplayer.h"

#include <LayerShellQt/Window>

#include <QScreen>
#include <QTest>

using Layer = LayerShellQt::Window;

// known by its class name, as the real one is
namespace PlasmaQuick
{
class Dialog : public QWindow
{
    Q_OBJECT
};
}

class TestPopupLayer : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { new PopupLayer(qApp); }

    void marginsCountFromTheScreen()
    {
        QCOMPARE(PopupLayer::margins({300, 500}, {0, 0, 1280, 800}), QMargins(300, 500, 0, 0));
        QCOMPARE(PopupLayer::margins({1500, 90}, {1280, 40, 1024, 768}), QMargins(220, 50, 0, 0));
    }

    void menuIsPlacedAndTakesKeys()
    {
        PlasmaQuick::Dialog menu;
        menu.setFlag(Qt::FramelessWindowHint);
        menu.setGeometry(120, 80, 200, 150);
        menu.create();
        const Layer *layer = menu.findChild<Layer *>();
        QVERIFY(layer);
        QCOMPARE(layer->scope(), QString::fromLatin1(PopupLayer::Scope));
        QCOMPARE(layer->anchors(), Layer::Anchors(Layer::AnchorTop) | Layer::AnchorLeft);
        QCOMPARE(layer->exclusionZone(), -1);
        QCOMPARE(layer->margins(), QMargins(120, 80, 0, 0));
        QCOMPARE(layer->keyboardInteractivity(), Layer::KeyboardInteractivityOnDemand);
        // opened again over another button
        menu.setX(400);
        menu.setVisible(true);
        QTRY_COMPARE(layer->margins(), QMargins(400, 80, 0, 0));
    }

    void clickElsewhereClosesTheMenu()
    {
        const auto catchers = [] {
            QList<ClickCatcher *> found;
            const auto windows = QGuiApplication::allWindows();
            for (QWindow *w : windows)
                if (auto *c = qobject_cast<ClickCatcher *>(w))
                    found << c;
            return found;
        };
        PlasmaQuick::Dialog menu;
        menu.setGeometry(120, 80, 200, 150);
        QVERIFY(catchers().isEmpty());
        // the first time and every other
        const auto screens = QGuiApplication::screens().size();
        menu.setVisible(true);
        QTRY_COMPARE(catchers().size(), screens);
        menu.setVisible(false);
        QTRY_VERIFY(catchers().isEmpty());
        menu.setVisible(true);
        QTRY_COMPARE(catchers().size(), screens);
        const Layer *behind = catchers().constFirst()->findChild<Layer *>();
        QVERIFY(behind);
        QCOMPARE(behind->exclusionZone(), 0);
        QCOMPARE(behind->keyboardInteractivity(), Layer::KeyboardInteractivityNone);
        QVERIFY(behind->layer() < menu.findChild<Layer *>()->layer());
        QTest::mouseClick(catchers().constFirst(), Qt::LeftButton, {}, {700, 500});
        QVERIFY(!menu.isVisible());
        QTRY_VERIFY(catchers().isEmpty());
    }

    void previewTakesNoKeys()
    {
        PlasmaQuick::Dialog preview;
        preview.setFlag(Qt::WindowDoesNotAcceptFocus);
        preview.create();
        const Layer *layer = preview.findChild<Layer *>();
        QVERIFY(layer);
        QCOMPARE(layer->keyboardInteractivity(), Layer::KeyboardInteractivityNone);
        QCOMPARE(layer->layer(), Layer::LayerTop);
    }

    void otherWindowsStayAsTheyAre()
    {
        QWindow window;
        window.create();
        QVERIFY(!window.findChild<Layer *>());
    }
};

QTEST_MAIN(TestPopupLayer)
#include "tst_popuplayer.moc"
