// The apps that can open a file, and which of them does it by itself.
#pragma once
#include <QStringList>
#include <QVariantList>

namespace Apps {
    QVariantList forType(const QString& mime);                 // [{ id: "org.dynos.Sigma.desktop", name, standard }], the standard one first
    QString      open(const QString& id, const QStringList& paths); // why not; empty if it was started
    void         setStandard(const QString& id, const QString& mime);
}
