// The Start applet as Plasma runs it: in a panel, with the shell's own
// frame around the applet, which has a popup of its own.

#include <Plasma/Applet>
#include <Plasma/Containment>
#include <Plasma/Corona>
#include <PlasmaQuick/AppletQuickItem>

#include <KPackage/PackageLoader>

#include <QFile>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{

class OneScreen : public Plasma::Corona
{
public:
    QRect area{0, 0, 1280, 800};

    QRect screenGeometry(int) const override
    {
        return area;
    }
    void resizeTo(const QSize &size)
    {
        area.setSize(size);
        Q_EMIT screenGeometryChanged(0);
    }

protected:
    int screenForContainment(const Plasma::Containment *) const override
    {
        return 0;
    }
};

} // namespace

class StartPopupTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_data;
    OneScreen *m_corona = nullptr;
    Plasma::Applet *m_applet = nullptr;
    PlasmaQuick::AppletQuickItem *m_item = nullptr;
    QQuickWindow *m_panel = nullptr;
    // every time Plasma's own popup came up
    int m_emptyPopups = 0;
    // every time Start's window was asked for a new frame
    int m_framesAsked = 0;

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::Show && watched->isWindowType() && watched->objectName() == u"popupWindow"_s)
            ++m_emptyPopups;
        if (event->type() == QEvent::UpdateRequest && watched == startWindow())
            ++m_framesAsked;
        return false;
    }

    static QQuickItem *named(QQuickItem *in, const QString &name)
    {
        if (in->objectName() == name)
            return in;
        const QList<QQuickItem *> children = in->childItems();
        for (QQuickItem *child : children) {
            if (QQuickItem *found = named(child, name))
                return found;
        }
        return nullptr;
    }

    static bool hasWindow(const QString &name)
    {
        const QWindowList windows = QGuiApplication::allWindows();
        return std::any_of(windows.cbegin(), windows.cend(), [&name](const QWindow *w) { return w->objectName() == name; });
    }

    // the window Start stands in
    static QQuickWindow *startWindow()
    {
        const QWindowList windows = QGuiApplication::allWindows();
        for (QWindow *w : windows) {
            auto *quick = qobject_cast<QQuickWindow *>(w);
            if (quick && named(quick->contentItem(), u"startContent"_s))
                return quick;
        }
        return nullptr;
    }

    static bool startShown()
    {
        const QQuickWindow *w = startWindow();
        return w && w->isVisible();
    }

private Q_SLOTS:
    // Start closed before each test, whatever the one before did
    void init()
    {
        if (startShown())
            startWindow()->hide();
        QTRY_VERIFY(!startShown());
    }

    void initTestCase()
    {
        QVERIFY(m_data.isValid());
        const QString plasmoids = m_data.path() + u"/plasma/plasmoids"_s;
        QVERIFY(QDir().mkpath(plasmoids));
        QVERIFY(QFile::link(QStringLiteral(RAYE_START_DIR), plasmoids + u"/org.raye.start"_s));
        const QByteArray dirs = qgetenv("XDG_DATA_DIRS");
        qputenv("XDG_DATA_DIRS", QByteArray(m_data.path().toUtf8() + ":" + (dirs.isEmpty() ? QByteArray("/usr/local/share:/usr/share") : dirs)));

        m_corona = new OneScreen;
        m_corona->setParent(this);
        m_corona->setKPackage(KPackage::PackageLoader::self()->loadPackage(u"Plasma/Shell"_s, u"org.kde.plasma.desktop"_s));
        QVERIFY(m_corona->kPackage().isValid());
        Plasma::Containment *panel = m_corona->createContainment(u"null"_s);
        QVERIFY(panel);
        panel->setFormFactor(Plasma::Types::Horizontal);
        panel->setLocation(Plasma::Types::BottomEdge);
        m_applet = panel->createApplet(u"org.raye.start"_s);
        QVERIFY(m_applet);
        m_item = PlasmaQuick::AppletQuickItem::itemForApplet(m_applet);
        QVERIFY(m_item);

        m_panel = new QQuickWindow;
        m_panel->setGeometry(0, 752, 1280, 48);
        m_item->setParentItem(m_panel->contentItem());
        m_item->setSize(QSizeF(400, 48));
        m_panel->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_panel));
        QTRY_VERIFY(m_item->property("compactRepresentationItem").value<QQuickItem *>());
        // Plasma made its popup too, or there would be nothing to watch
        QTRY_VERIFY(hasWindow(u"popupWindow"_s));
        qApp->installEventFilter(this);
    }

    // The lone Win key reaches the applet as "activated", and Plasma then
    // expands it: its own popup must not come up next to Start.
    void winKeyShowsStartAlone()
    {
        m_emptyPopups = 0;
        Q_EMIT m_applet->activated();
        QTRY_VERIFY(startShown());
        QCOMPARE(m_emptyPopups, 0);
        QVERIFY(!m_item->isExpanded());

        // pressed again and again, faster than Start slides
        for (int i = 0; i < 9; ++i) {
            Q_EMIT m_applet->activated();
            QTest::qWait(30);
        }
        QTRY_VERIFY(!startShown());
        QCOMPARE(m_emptyPopups, 0);
        QVERIFY(!m_item->isExpanded());
    }

    // Start fits the screen it stands on, also when that changes under it.
    void startFollowsTheScreen()
    {
        Q_EMIT m_applet->activated();
        QTRY_VERIFY(startShown());
        const QQuickWindow *start = startWindow();
        const QQuickItem *content = named(start->contentItem(), u"startContent"_s);
        const qreal before = content->height();
        const int left = start->x();

        m_panel->setGeometry(0, 552, 1000, 48);
        m_corona->resizeTo(QSize(1000, 600));
        QTRY_VERIFY2(content->height() <= 600 - 48, qPrintable(u"%1 high, %2 before"_s.arg(content->height()).arg(before)));
        QTRY_VERIFY2(start->y() >= 0 && start->y() + start->height() <= 600, qPrintable(u"%1 + %2"_s.arg(start->y()).arg(start->height())));
        QTRY_COMPARE(start->x(), left - 140);
        QVERIFY(startShown());

        // and back
        m_panel->setGeometry(0, 752, 1280, 48);
        m_corona->resizeTo(QSize(1280, 800));
        QTRY_COMPARE(content->height(), before);
        QTRY_COMPARE(start->x(), left);
        Q_EMIT m_applet->activated();
        QTRY_VERIFY(!startShown());
    }

    // The taskbar takes its new place well after the screen has changed, and
    // only its height on the screen differs: Start still ends up right above it.
    void startFollowsTheTaskbar()
    {
        Q_EMIT m_applet->activated();
        QTRY_VERIFY(startShown());
        const QQuickWindow *start = startWindow();
        const auto gap = [this, start] { return m_panel->y() - (start->y() + start->height()); };
        const int before = gap();

        m_corona->resizeTo(QSize(1280, 700));
        QTest::qWait(300);
        m_panel->setPosition(0, 652);
        QTRY_COMPARE(gap(), before);
        QVERIFY(startShown());

        m_corona->resizeTo(QSize(1280, 800));
        QTest::qWait(300);
        m_panel->setPosition(0, 752);
        QTRY_COMPARE(gap(), before);

        // Room for more than Start's largest size: it moves and keeps its
        // size, and asks for a frame, which the window manager waits for.
        m_corona->resizeTo(QSize(1280, 900));
        QTest::qWait(500);
        const QSize size = start->size();
        m_framesAsked = 0;
        m_panel->setPosition(0, 852);
        QTRY_COMPARE(gap(), before);
        QTRY_VERIFY(m_framesAsked > 0);
        QCOMPARE(start->size(), size);
    }

    void cleanupTestCase()
    {
        qApp->removeEventFilter(this);
        delete m_panel;
    }
};

QTEST_MAIN(StartPopupTest)

#include "tst_startpopup.moc"
