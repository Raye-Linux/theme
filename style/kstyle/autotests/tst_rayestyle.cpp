/*
 * SPDX-FileCopyrightText: 2026 techoraye
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

// The Raye style draws Windows 11 sizes (theming spec 1.9, 3.3 and 3.12):
// 32 px controls and menu items, 20 px check boxes, thin scroll bars that
// float over the content, 3 px progress bars, tooltips after 500 ms.
// Sizes are asked from the style; a few pictures are checked pixel by pixel.

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QAbstractItemView>
#include <QListWidget>
#include <QMainWindow>
#include <QButtonGroup>
#include <QMenu>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QScopeGuard>
#include <QScrollBar>
#include <QStandardPaths>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleOptionMenuItem>
#include <QTest>
#include <QTabBar>
#include <QToolBar>
#include <QToolButton>

namespace
{
QPalette nightPalette()
{
    QPalette p;
    p.setColor(QPalette::Window, QColor(0x13, 0x0E, 0x1F));
    p.setColor(QPalette::WindowText, QColor(0xF3, 0xEA, 0xFF));
    p.setColor(QPalette::Base, QColor(0x1B, 0x15, 0x29));
    p.setColor(QPalette::AlternateBase, QColor(0x22, 0x1B, 0x33));
    p.setColor(QPalette::Text, QColor(0xF3, 0xEA, 0xFF));
    p.setColor(QPalette::Button, QColor(0x26, 0x1F, 0x38));
    p.setColor(QPalette::ButtonText, QColor(0xF3, 0xEA, 0xFF));
    p.setColor(QPalette::Highlight, QColor(0x7B, 0x3C, 0xFF));
    p.setColor(QPalette::HighlightedText, QColor(0xFF, 0xFF, 0xFF));
    p.setColor(QPalette::Link, QColor(0xB4, 0x8C, 0xFF));
    p.setColor(QPalette::PlaceholderText, QColor(0xB9, 0xA8, 0xD6));
    return p;
}

QPalette dayPalette()
{
    QPalette palette(QColor(0xF5, 0xF4, 0xF7));
    for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) {
        palette.setColor(role, QColor(0x17, 0x15, 0x1C));
    }
    palette.setColor(QPalette::Base, Qt::white);
    palette.setColor(QPalette::Highlight, QColor(0x7B, 0x3C, 0xFF));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    return palette;
}

// number of rows of `image` that hold a pixel visibly different from `background`
int paintedRows(const QImage &image, const QColor &background)
{
    int rows = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor c(image.pixelColor(x, y));
            if (qAbs(c.red() - background.red()) + qAbs(c.green() - background.green()) + qAbs(c.blue() - background.blue()) > 24) {
                ++rows;
                break;
            }
        }
    }
    return rows;
}
}

class TestRayeStyle : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStyle *style = QStyleFactory::create(QStringLiteral("Raye"));
        QVERIFY(style);
        QApplication::setStyle(style);
        QApplication::setPalette(nightPalette());
    }

    void controlsAre32PixelsTall()
    {
        QPushButton button(QStringLiteral("Restart now"));
        QCOMPARE(button.sizeHint().height(), 32);
        QLineEdit edit;
        QCOMPARE(edit.sizeHint().height(), 32);
        QComboBox combo;
        combo.addItem(QStringLiteral("Recommended"));
        QCOMPARE(combo.sizeHint().height(), 32);
        // text has 11 px of padding left and right, and buttons are at least 64 wide
        QPushButton ok(QStringLiteral("OK"));
        QVERIFY(ok.sizeHint().width() >= 64);
    }

    void checkBoxIs20()
    {
        QCheckBox box(QStringLiteral("On"));
        QCOMPARE(box.style()->pixelMetric(QStyle::PM_IndicatorWidth, nullptr, &box), 20);
        QCOMPARE(box.style()->pixelMetric(QStyle::PM_ExclusiveIndicatorHeight, nullptr, &box), 20);
        QCOMPARE(box.style()->pixelMetric(QStyle::PM_CheckBoxLabelSpacing, nullptr, &box), 8);
    }

    void menuItemsAre32()
    {
        QMenu menu;
        QStyleOptionMenuItem option;
        option.initFrom(&menu);
        option.menuItemType = QStyleOptionMenuItem::Normal;
        option.text = QStringLiteral("Copy\tCtrl+C");
        option.maxIconWidth = 16;
        const QSize size(menu.style()->sizeFromContents(QStyle::CT_MenuItem, &option, QSize(), &menu));
        QCOMPARE(size.height(), 32);
        // 4 px of padding around the items
        QCOMPARE(menu.style()->pixelMetric(QStyle::PM_MenuHMargin, nullptr, &menu), 4);
        QCOMPARE(menu.style()->pixelMetric(QStyle::PM_MenuVMargin, nullptr, &menu), 4);

        // a plain separator: a 1 px line with 4 px above and below
        option.menuItemType = QStyleOptionMenuItem::Separator;
        option.text.clear();
        QCOMPARE(menu.style()->sizeFromContents(QStyle::CT_MenuItem, &option, QSize(), &menu).height(), 9);
    }

    // RAYE_STYLE_SHOTS=folder keeps pictures to look at
    void pictures(const QString &look)
    {
        const QString dir = qEnvironmentVariable("RAYE_STYLE_SHOTS");
        if (dir.isEmpty()) {
            return;
        }
        QDir().mkpath(dir);
        for (const bool night : {false, true}) {
            const QPalette palette = night ? nightPalette() : dayPalette();
            QWidget window;
            window.setPalette(palette);
            window.resize(520, 250);
            QMenu menu;
            menu.setPalette(palette);
            menu.addAction(QIcon::fromTheme(QStringLiteral("edit-copy")), QStringLiteral("Copy\tCtrl+C"));
            QAction *paste = menu.addAction(QStringLiteral("Paste"));
            menu.addSeparator();
            QAction *checked = menu.addAction(QStringLiteral("Show hidden files"));
            checked->setCheckable(true);
            checked->setChecked(true);
            menu.addMenu(QStringLiteral("New"));
            menu.addAction(QStringLiteral("Not possible"))->setEnabled(false);
            menu.setActiveAction(paste);
            menu.resize(menu.sizeHint());
            QPushButton plain(QStringLiteral("Cancel"), &window), main(QStringLiteral("Restart now"), &window), off(QStringLiteral("Not now"), &window);
            main.setDefault(true);
            off.setEnabled(false);
            int y = 10;
            for (QPushButton *button : {&plain, &main, &off}) {
                button->setPalette(palette);
                button->setGeometry(330, y, 150, 32);
                y += 45;
            }
            QImage image(window.size() * 2, QImage::Format_ARGB32);
            image.setDevicePixelRatio(2);
            image.fill(palette.color(QPalette::Window));
            QPainter painter(&image);
            for (QWidget *widget : std::initializer_list<QWidget *>{&plain, &main, &off}) {
                widget->render(&painter, widget->pos());
            }
            menu.render(&painter, QPoint(10, 10));
            QTabBar tabs(&window);
            for (const char *title : {"~ : bash", "Planting list.txt", "Notes"}) {
                tabs.addTab(QString::fromLatin1(title));
            }
            tabs.setPalette(palette);
            tabs.setCurrentIndex(1);
            tabs.resize(tabs.sizeHint());
            tabs.render(&painter, QPoint(10, 205));
            QButtonGroup group;
            for (int i = 0; i < 4; ++i) {
                auto tool = new QToolButton(&window);
                tool->setPalette(palette);
                tool->setIcon(QIcon::fromTheme(QStringLiteral("draw-line")));
                tool->setAutoRaise(true);
                tool->setCheckable(true);
                group.addButton(tool);
                tool->setChecked(i == 2);
                tool->resize(34, 34);
                tool->render(&painter, QPoint(330 + 38 * i, 145));
            }
            painter.end();
            image.save(dir + u'/' + look + (night ? QStringLiteral("-night.png") : QStringLiteral("-day.png")));
        }
    }

    // the person's own shapes go over every look, and a wrong value counts as none
    void ownShapesWinOverTheLook()
    {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        QVERIFY(QDir().mkpath(dir));
        const QString path = dir + QStringLiteral("/rayeshellrc");
        const auto clean = qScopeGuard([path] {
            QFile::remove(path);
            QMetaObject::invokeMethod(QApplication::style(), "configurationChanged");
        });
        const auto write = [path](const QByteArray &text) {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
            file.write(text);
            file.close();
            QVERIFY(QMetaObject::invokeMethod(QApplication::style(), "configurationChanged"));
        };
        const auto height = [] {
            return QPushButton(QStringLiteral("Restart now")).sizeHint().height();
        };
        // how far the corner pixel of an accent button is from the window
        const auto cornerFilled = [] {
            QPushButton button(QStringLiteral("OK"));
            button.setPalette(nightPalette());
            button.setDefault(true);
            button.resize(80, 32);
            return button.grab().toImage().pixelColor(0, 0).blue() - nightPalette().color(QPalette::Window).blue();
        };
        const int usual = cornerFilled();
        write("[Shapes]\nCorners=0\nDensity=compact\n");
        QCOMPARE(height(), 28);
        // the edge covers a quarter of the corner pixel
        const int sharp = cornerFilled();
        QVERIFY2(sharp > usual + 30, qPrintable(QString::number(sharp) + u' ' + QString::number(usual)));
        write("[Appearance]\nLook=windows10\n[Shapes]\nCorners=200\nDensity=roomy\n");
        QCOMPARE(height(), 36);
        QVERIFY(cornerFilled() <= usual);
        write("[Shapes]\nCorners=900\nOpacity=2\nDensity=huge\n");
        QCOMPARE(height(), 32);
        QCOMPARE(cornerFilled(), usual);
    }

    // the Windows 10 look: square corners, denser menus, and back, while the app runs
    void followsTheLook()
    {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        QVERIFY(QDir().mkpath(dir));
        const QString path = dir + QStringLiteral("/rayeshellrc");
        const auto clean = qScopeGuard([path] {
            QFile::remove(path);
            QMetaObject::invokeMethod(QApplication::style(), "configurationChanged");
        });
        const auto choose = [path](const char *look) {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
            file.write(QByteArray("[Appearance]\nLook=") + look + '\n');
            file.close();
            QVERIFY(QMetaObject::invokeMethod(QApplication::style(), "configurationChanged"));
        };
        const auto rowHeight = [] {
            QMenu menu;
            QStyleOptionMenuItem option;
            option.initFrom(&menu);
            option.menuItemType = QStyleOptionMenuItem::Normal;
            option.text = QStringLiteral("Copy");
            option.maxIconWidth = 16;
            return menu.style()->sizeFromContents(QStyle::CT_MenuItem, &option, QSize(), &menu).height();
        };
        // how far the corner pixel of an accent button is from the window
        const auto cornerFilled = [] {
            QPushButton button(QStringLiteral("OK"));
            button.setPalette(nightPalette());
            button.setDefault(true);
            button.resize(80, 32);
            const QColor corner(button.grab().toImage().pixelColor(0, 0));
            return corner.blue() - nightPalette().color(QPalette::Window).blue();
        };
        // a pixel of a tab, near its left edge; the second tab is the chosen one
        const auto tabRow = [](int index, int y) {
            QTabBar tabs;
            tabs.setPalette(nightPalette());
            tabs.addTab(QStringLiteral("one"));
            tabs.addTab(QStringLiteral("two"));
            tabs.setCurrentIndex(1);
            tabs.resize(tabs.sizeHint());
            QImage image(tabs.size(), QImage::Format_ARGB32);
            image.fill(nightPalette().color(QPalette::Window));
            tabs.render(&image, QPoint(), QRegion(), QWidget::DrawChildren);
            return image.pixelColor(tabs.tabRect(index).left() + 6, y);
        };
        const QColor flatTab = tabRow(0, 1);
        QCOMPARE(tabRow(0, 15), flatTab);
        pictures(QStringLiteral("windows11"));
        QCOMPARE(rowHeight(), 32);
        const int rounded = cornerFilled();
        choose("windows10");
        QCOMPARE(rowHeight(), 24);
        QVERIFY2(cornerFilled() > rounded + 30, qPrintable(QString::number(cornerFilled()) + u' ' + QString::number(rounded)));
        QMenu menu;
        QCOMPARE(menu.style()->pixelMetric(QStyle::PM_MenuHMargin, nullptr, &menu), 2);
        // the chosen tab has the accent along its top, the other one is flat
        QCOMPARE(tabRow(1, 0).rgb(), nightPalette().color(QPalette::Highlight).rgb());
        QCOMPARE(tabRow(0, 15), tabRow(0, 1));
        pictures(QStringLiteral("windows10"));
        choose("windows7");
        QCOMPARE(rowHeight(), 24);
        QCOMPARE(menu.style()->pixelMetric(QStyle::PM_MenuHMargin, nullptr, &menu), 3);
        {
            // a glossy key: the upper half is lighter than the lower one
            QPushButton button;
            button.setPalette(nightPalette());
            button.resize(80, 32);
            const QImage key(button.grab().toImage());
            QVERIFY(key.pixelColor(20, 14).lightness() > key.pixelColor(20, 18).lightness() + 10);
        }
        {
            // the row of buttons at the top of a window, and not one at its side
            QMainWindow window;
            window.setPalette(nightPalette());
            const auto row = [&window](Qt::ToolBarArea area) {
                QToolBar *bar = window.addToolBar(QStringLiteral("Main"));
                window.addToolBar(area, bar);
                bar->addAction(QStringLiteral("Open"));
                window.resize(400, 200);
                window.show();
                bar->resize(400, 40);
                const QImage image(bar->grab().toImage());
                delete bar;
                return qAbs(image.pixelColor(image.width() - 3, image.height() / 4).blue() - image.pixelColor(image.width() - 3, image.height() - 1).blue());
            };
            QVERIFY(row(Qt::TopToolBarArea) > 10);
            QCOMPARE(row(Qt::BottomToolBarArea), 0);
        }
        // how much lighter the upper half of a tool at rest is than the lower
        const auto toolShine = [](bool group, bool inBar) {
            QToolBar bar;
            QWidget plain;
            QButtonGroup tools;
            QToolButton button(inBar ? static_cast<QWidget *>(&bar) : &plain);
            button.setPalette(nightPalette());
            button.setAutoRaise(true);
            button.setCheckable(true);
            if (group) {
                tools.addButton(&button);
            }
            button.resize(34, 34);
            QImage image(button.size(), QImage::Format_ARGB32);
            image.fill(nightPalette().color(QPalette::Window));
            button.render(&image, QPoint(), QRegion(), QWidget::DrawChildren);
            return image.pixelColor(8, 15).lightness() - image.pixelColor(8, 19).lightness();
        };
        QVERIFY(toolShine(true, false) > 10);
        QCOMPARE(toolShine(false, false), 0);
        QCOMPARE(toolShine(true, true), 0);
        QVERIFY(tabRow(0, 15).lightness() > tabRow(0, 19).lightness() + 10);
        pictures(QStringLiteral("windows7"));
        choose("retro");
        {
            // the marked row by day: the look's white text on its blue
            QMenu menu;
            menu.setPalette(dayPalette());
            menu.setActiveAction(menu.addAction(QStringLiteral("MMMM")));
            menu.resize(menu.sizeHint());
            const QImage row(menu.grab().toImage());
            int white = 0;
            for (int x = 40; x < row.width() - 4; ++x) {
                for (int y = 6; y < row.height() - 6; ++y) {
                    white += row.pixelColor(x, y).lightness() > 180;
                }
            }
            QVERIFY2(white > 10, qPrintable(QString::number(white)));
        }
        QCOMPARE(rowHeight(), 24);
        pictures(QStringLiteral("retro"));
        choose("blocks");
        pictures(QStringLiteral("blocks"));
        choose("windows11");
        QCOMPARE(rowHeight(), 32);
        QCOMPARE(cornerFilled(), rounded);
        QCOMPARE(tabRow(0, 1), flatTab);
    }

    void listRowsAre32()
    {
        QListWidget list;
        list.addItem(QStringLiteral("Display"));
        list.show();
        QVERIFY(QTest::qWaitForWindowExposed(&list));
        QCOMPARE(list.visualItemRect(list.item(0)).height(), 32);
    }

    void scrollBarsAreThinAndFloat()
    {
        QScrollBar bar(Qt::Horizontal);
        QCOMPARE(bar.style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, &bar), 12);
        QVERIFY(bar.style()->styleHint(QStyle::SH_ScrollBar_Transient, nullptr, &bar));
        // Qt Quick scroll bars are left alone
        QVERIFY(!bar.style()->styleHint(QStyle::SH_ScrollBar_Transient, nullptr, nullptr));
    }

    void scrollBarAtRestIsAThinLine()
    {
        QWidget window;
        window.setAutoFillBackground(true);
        auto bar = new QScrollBar(Qt::Horizontal, &window);
        bar->setRange(0, 100);
        bar->setPageStep(30);
        bar->setGeometry(0, 0, 200, 12);
        window.resize(200, 12);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const QImage image(bar->grab().toImage());
        // only the 2 px resting line is painted, no separator, no track
        const int rows(paintedRows(image, nightPalette().color(QPalette::Window)));
        QVERIFY2(rows >= 1 && rows <= 3, qPrintable(QString::number(rows)));
        // and it sits 2 px from the outer (bottom) edge
        QVERIFY(paintedRows(image.copy(0, 0, 200, 7), nightPalette().color(QPalette::Window)) == 0);
    }

    void progressBarIs3()
    {
        QProgressBar bar;
        bar.setTextVisible(false);
        bar.setRange(0, 100);
        bar.setValue(50);
        bar.resize(200, 24);
        QStyleOptionProgressBar option;
        option.initFrom(&bar);
        option.state |= QStyle::State_Horizontal;
        option.minimum = 0;
        option.maximum = 100;
        option.progress = 50;
        option.textVisible = false;
        // the bar is 3 px, centred in whatever height the widget gets
        QCOMPARE(bar.style()->subElementRect(QStyle::SE_ProgressBarGroove, &option, &bar).height(), 3);
    }

    void tooltipTiming()
    {
        QWidget w;
        QCOMPARE(w.style()->styleHint(QStyle::SH_ToolTip_WakeUpDelay, nullptr, &w), 500);
        QCOMPARE(w.style()->styleHint(QStyle::SH_ToolTip_FallAsleepDelay, nullptr, &w), 100);
    }

    void comboListOpensOverTheField()
    {
        QComboBox combo;
        combo.addItem(QStringLiteral("Raye"));
        QStyleOptionComboBox option;
        option.initFrom(&combo);
        option.editable = false;
        QVERIFY(combo.style()->styleHint(QStyle::SH_ComboBox_Popup, &option, &combo));
        option.editable = true;
        QVERIFY(!combo.style()->styleHint(QStyle::SH_ComboBox_Popup, &option, &combo));
    }

    void comboListItemsAre32()
    {
        QComboBox combo;
        combo.addItems({QStringLiteral("Recommended"), QStringLiteral("Other"), QStringLiteral("Off")});
        combo.show();
        QVERIFY(QTest::qWaitForWindowExposed(&combo));
        combo.showPopup();
        QTRY_VERIFY(combo.view()->isVisible());
        // menu items, not menu items plus the list margins
        QCOMPARE(combo.view()->visualRect(combo.model()->index(0, 0)).height(), 32);
        combo.hidePopup();
    }
};

QTEST_MAIN(TestRayeStyle)

#include "tst_rayestyle.moc"
