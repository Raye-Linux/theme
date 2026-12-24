// What the card's QML talks to.
#pragma once

#include "choices.h"

#include <QObject>
#include <QVariantList>

class Card : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QVariantList points READ points CONSTANT)

public:
    explicit Card(const Choices &choices, QObject *parent = nullptr);

    QString version() const;
    QVariantList points() const;

    // opens what the point is about; nothing to open is fine
    Q_INVOKABLE void show(int point);
    Q_INVOKABLE bool never();

Q_SIGNALS:
    void openFailed();
    // the tour has started
    void toured();

private:
    Choices m_choices;
};
