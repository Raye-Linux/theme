// The runner of tst_card.qml: Qt's, with i18nd() for the card.
#include <KLocalizedQmlContext>

#include <QQmlEngine>
#include <QtQuickTest>

class Setup : public QObject
{
    Q_OBJECT
public Q_SLOTS:
    void qmlEngineAvailable(QQmlEngine *engine)
    {
        KLocalization::setupLocalizedContext(engine);
    }
};

QUICK_TEST_MAIN_WITH_SETUP(whatsnew, Setup)
#include "tst_card.moc"
