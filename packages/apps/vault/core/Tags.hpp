// Tags: words in the attribute user.xdg.tags, which KDE and others use as well. Seven of them have a colour.
#pragma once
#include <QString>
#include <QStringList>
#include <QVariantList>

namespace Tags {
    QVariantList colours();                                    // [{ name: "Red", colour: "#ff3b30" }, ...]
    QString      colour(const QString& tag);                   // empty for a word of the user's own
    QStringList  of(const QString& path);
    QString      set(const QString& path, const QStringList& tags); // why not; empty if it worked
}
