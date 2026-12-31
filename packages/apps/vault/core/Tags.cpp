#include "Tags.hpp"
#include "Files.hpp"

#include <QVariantMap>
#include <cerrno>

namespace {
    constexpr auto ATTRIBUTE = "user.xdg.tags";
    const QList<std::pair<QString, QString>> COLOURS = {{"Red", "#ff3b30"},  {"Orange", "#ff9500"}, {"Yellow", "#ffcc00"}, {"Green", "#34c759"},
                                                        {"Blue", "#0a84ff"}, {"Purple", "#af52de"}, {"Gray", "#8e8e93"}};
}

QVariantList Tags::colours() {
    QVariantList all;
    for (const auto& [name, colour] : COLOURS)
        all << QVariantMap{{"name", name}, {"colour", colour}};
    return all;
}

QString Tags::colour(const QString& tag) {
    for (const auto& [name, colour] : COLOURS)
        if (name.compare(tag, Qt::CaseInsensitive) == 0)
            return colour;
    return {};
}

QStringList Tags::of(const QString& path) {
    QStringList all = QString::fromUtf8(Files::attribute(Files::bytes(path), ATTRIBUTE)).split(u',', Qt::SkipEmptyParts);
    for (auto& tag : all)
        tag = tag.trimmed();
    all.removeDuplicates();
    all.removeAll(QString());
    return all;
}

QString Tags::set(const QString& path, const QStringList& tags) {
    QStringList all = tags;
    for (auto& tag : all)
        tag = tag.remove(u',').simplified();                   // the comma is what divides them
    all.removeDuplicates();
    all.removeAll(QString());
    if (Files::setAttribute(Files::bytes(path), ATTRIBUTE, all.join(u',').toUtf8()))
        return {};
    return errno == ENOTSUP ? QStringLiteral("This disk cannot keep tags.") : Files::trouble(Files::bytes(path), errno).what;
}
