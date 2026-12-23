// SPDX-License-Identifier: GPL-3.0-or-later
// The sound set follows the look, and never over a person's own choice.
#include "looksound.h"
#include "shellsettings.h"

#include <KConfigGroup>

#include <QDir>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class TestLookSound : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;

    void write(const QString &path, const QByteArray &data)
    {
        const QString file = m_dir.filePath(path);
        QDir().mkpath(QFileInfo(file).absolutePath());
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(data);
    }

    KSharedConfigPtr globals()
    {
        return KSharedConfig::openConfig(u"kdeglobals"_s);
    }

    QString theme()
    {
        globals()->reparseConfiguration();
        return globals()->group(u"Sounds"_s).readEntry("Theme", QString());
    }

    void set(const char *key, const QString &value)
    {
        globals()->group(u"Sounds"_s).writeEntry(key, value);
        globals()->sync();
    }

private Q_SLOTS:
    void initTestCase()
    {
        qputenv("XDG_DATA_HOME", m_dir.filePath(u"data"_s).toUtf8());
        qputenv("XDG_DATA_DIRS", m_dir.filePath(u"none"_s).toUtf8());
        qputenv("XDG_CONFIG_HOME", m_dir.filePath(u"config"_s).toUtf8());
        write(u"data/raye/looks/windows7/look.json"_s, R"({"format": 1, "sounds": "raye-7"})");
        write(u"data/raye/looks/windows10/look.json"_s, R"({"format": 1, "sounds": "raye-10"})");
        write(u"data/raye/looks/retro/look.json"_s, R"({"format": 1, "sounds": "../x"})");
        write(u"data/sounds/raye-7/index.theme"_s, "[Sound Theme]\n");
    }

    void init()
    {
        globals()->deleteGroup(u"Sounds"_s);
        globals()->sync();
    }

    void setOfALook()
    {
        QCOMPARE(LookSound::setOf(u"windows7"_s), u"raye-7"_s);
        QCOMPARE(LookSound::setOf(u"windows11"_s), u"raye"_s);
        // named but not installed, and not a name at all
        QCOMPARE(LookSound::setOf(u"windows10"_s), u"raye"_s);
        QCOMPARE(LookSound::setOf(u"retro"_s), u"raye"_s);
    }

    void followsTheLook()
    {
        LookSound::follow(u"windows7"_s, globals());
        QCOMPARE(theme(), u"raye-7"_s);
        LookSound::follow(u"windows11"_s, globals());
        QCOMPARE(theme(), u"raye"_s);
    }

    void keepsAChoice()
    {
        set("Theme", u"raye"_s);
        set("ThemeChosen", u"true"_s);
        LookSound::follow(u"windows7"_s, globals());
        QCOMPARE(theme(), u"raye"_s);
    }

    void keepsAnotherTheme()
    {
        set("Theme", u"ocean"_s);
        LookSound::follow(u"windows7"_s, globals());
        QCOMPARE(theme(), u"ocean"_s);
    }

    void leavesSoundsOff()
    {
        set("Enable", u"false"_s);
        LookSound::follow(u"windows7"_s, globals());
        QCOMPARE(globals()->group(u"Sounds"_s).readEntry("Enable", true), false);
    }

    void followsWhoeverWritesTheLook()
    {
        ShellSettings settings(KSharedConfig::openConfig(u"rayeshellrc"_s, KConfig::SimpleConfig));
        KConfig other(u"rayeshellrc"_s, KConfig::SimpleConfig);
        other.group(u"Appearance"_s).writeEntry("Look", u"windows7"_s, KConfig::Notify);
        other.sync();
        QTRY_COMPARE(theme(), u"raye-7"_s);
    }
};

QTEST_GUILESS_MAIN(TestLookSound)

#include "tst_looksound.moc"
