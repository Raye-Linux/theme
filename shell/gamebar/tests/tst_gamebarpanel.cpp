// The game bar on stand-ins: the numbers, the line that says why one is
// missing, the buttons, the levels, and Esc.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#include <KLocalizedQmlContext>

#include <QDir>
#include <QFile>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class TestGameBarPanel : public QObject
{
    Q_OBJECT

    QTemporaryDir m_share;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QObject> m_fixture;
    QQuickWindow *m_window = nullptr;
    QObject *m_bar = nullptr;

    QQuickItem *item(const QString &name, QQuickItem *from = nullptr)
    {
        if (!from)
            from = m_window->contentItem();
        if (from->objectName() == name)
            return from;
        const auto children = from->childItems();
        for (QQuickItem *child : children) {
            if (QQuickItem *found = item(name, child))
                return found;
        }
        return nullptr;
    }
    void click(QQuickItem *i)
    {
        QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, i->mapToScene(QPointF(i->width() / 2, i->height() / 2)).toPoint());
    }
    QStringList calls() const { return m_fixture->property("calls").toStringList(); }

private Q_SLOTS:
    // the looks of this source: none is installed where the package is built
    void initTestCase()
    {
        QVERIFY(QDir(m_share.path()).mkpath(u"raye"_s));
        QVERIFY(QFile::link(QStringLiteral(RAYE_LOOKS_DIR), m_share.filePath(u"raye/looks"_s)));
        qputenv("XDG_DATA_DIRS", QByteArray(m_share.path().toUtf8() + ":/usr/local/share:/usr/share"));
    }
    void init()
    {
        m_engine = std::make_unique<QQmlEngine>();
        m_engine->addImportPath(QStringLiteral(RAYE_THEME_QML_DIR));
        m_engine->addImportPath(QStringLiteral(RAYE_SHELL_QML_DIR));
        KLocalization::setupLocalizedContext(m_engine.get());
        QQmlComponent c(m_engine.get(), QUrl::fromLocalFile(QStringLiteral(RAYE_GAMEBAR_TESTS "/fixture.qml")));
        m_fixture.reset(c.create());
        QVERIFY2(m_fixture, qPrintable(c.errorString()));
        m_window = qobject_cast<QQuickWindow *>(m_fixture.get());
        m_bar = m_fixture->property("bar").value<QObject *>();
        m_window->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_window));
        m_fixture->property("panel").value<QQuickItem *>()->forceActiveFocus();
    }
    void cleanup()
    {
        m_fixture.reset();
        m_engine.reset();
    }

    void theTwoTemperatures()
    {
        QCOMPARE(item(u"cpu"_s)->property("value").toString(), u"61 °C"_s);
        QCOMPARE(item(u"gpu"_s)->property("value").toString(), u"70 °C"_s);
        // not known is a dash, never a zero
        m_bar->setProperty("cpuTemp", -1);
        QCOMPARE(item(u"cpu"_s)->property("value").toString(), u"–"_s);
    }

    void theLineSaysWhereTheFrameRateIs_data()
    {
        QTest::addColumn<QString>("counter");
        QTest::addColumn<QString>("words");
        QTest::newRow("off") << u"off"_s << u"is off"_s;
        QTest::newRow("sign in") << u"signin"_s << u"next time you sign in"_s;
        QTest::newRow("on") << u"on"_s << u"in a corner"_s;
    }
    void theLineSaysWhereTheFrameRateIs()
    {
        QFETCH(QString, counter);
        QFETCH(QString, words);
        m_bar->setProperty("counter", counter);
        QVERIFY(item(u"counterText"_s)->isVisible());
        QVERIFY(item(u"counterText"_s)->property("text").toString().contains(words));
        QCOMPARE(item(u"settings"_s)->isVisible(), counter == u"off"_s);
    }

    // the picture is taken once the bar is gone
    void aScreenshotIsTakenWithoutTheBar()
    {
        click(item(u"screenshot"_s));
        QTRY_COMPARE(calls(), QStringList{u"closed screenshot"_s});
    }

    void recordingStartsAndStops()
    {
        QCOMPARE(item(u"record"_s)->property("text").toString(), u"Record"_s);
        QVERIFY(item(u"recordText"_s)->property("text").toString().contains(u"click the screen"_s));
        m_bar->setProperty("recording", true);
        QCOMPARE(item(u"record"_s)->property("text").toString(), u"Stop recording"_s);
        // a screenshot would end the recording
        QVERIFY(!item(u"screenshot"_s)->isEnabled());
        click(item(u"record"_s));
        QTRY_COMPARE(calls(), QStringList{u"closed record"_s});
    }

    void withoutTheRecorderNothingToPress()
    {
        m_bar->setProperty("recorderInstalled", false);
        // read once at the start in the real one
        QVERIFY(!item(u"record"_s)->isEnabled());
        QVERIFY(!item(u"screenshot"_s)->isEnabled());
    }

    void theLevels()
    {
        QQuickItem *slider = item(u"slider"_s, item(u"volume"_s));
        QCOMPARE(slider->property("value").toInt(), 40);
        slider->forceActiveFocus();
        QTest::keyClick(m_window, Qt::Key_Right);
        QCOMPARE(calls(), QStringList{u"volume 41"_s});
        click(item(u"mute"_s, item(u"microphone"_s)));
        QVERIFY(item(u"microphone"_s)->property("muted").toBool());
        QVERIFY(!item(u"volume"_s)->property("muted").toBool());
    }

    void noMicrophoneNoRow()
    {
        m_fixture->property("sound").value<QObject *>()->setProperty("micAvailable", false);
        QVERIFY(!item(u"microphone"_s)->isVisible());
        QVERIFY(item(u"volume"_s)->isVisible());
    }

    // flat in Raye, glossy keys where the look has them
    void theButtonsFollowTheLook()
    {
        m_fixture->setProperty("look", u"windows11"_s);
        QVERIFY(!item(u"barKey"_s, item(u"screenshot"_s)));
        m_fixture->setProperty("look", u"windows7"_s);
        QTRY_VERIFY(item(u"barKey"_s, item(u"screenshot"_s)));
        QVERIFY(item(u"barKey"_s, item(u"record"_s)));
        m_fixture->setProperty("look", u"windows10"_s);
        QTRY_VERIFY(!item(u"barKey"_s, item(u"screenshot"_s)));
    }

    void escAndWinGClose()
    {
        QTest::keyClick(m_window, Qt::Key_Escape);
        QTRY_COMPARE(calls(), QStringList{u"closed "_s});
        // once is enough
        QMetaObject::invokeMethod(m_bar, "closeRequested");
        QTest::qWait(50);
        QCOMPARE(calls().size(), 1);
    }
};

QTEST_MAIN(TestGameBarPanel)
#include "tst_gamebarpanel.moc"
