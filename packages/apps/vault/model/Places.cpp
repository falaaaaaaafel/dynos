#include "Places.hpp"
#include "../core/Tags.hpp"

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

namespace {
    QVariantMap row(const QString& id, const QString& name, const QString& glyph, const QString& location, const QVariantMap& more = {}) {
        QVariantMap r{{"id", id}, {"name", name}, {"glyph", glyph}, {"location", location}, {"tint", ""}, {"ejects", false}};
        r.insert(more);
        return r;
    }
    const QList<std::pair<QStandardPaths::StandardLocation, const char*>> USUAL = {
        {QStandardPaths::DesktopLocation, "monitor"}, {QStandardPaths::DocumentsLocation, "file-text"}, {QStandardPaths::DownloadLocation, "download"},
        {QStandardPaths::PicturesLocation, "image"},  {QStandardPaths::MusicLocation, "music"},         {QStandardPaths::MoviesLocation, "film"},
    };
    QString glyphOf(const QString& path) {
        if (path == QDir::homePath())
            return "house";
        for (const auto& [where, glyph] : USUAL)
            if (path == QStandardPaths::writableLocation(where))
                return glyph;
        return "folder";
    }
}

Places::Places(QObject* parent) : QObject(parent) {
    connect(&m_drives, &Drives::changed, this, &Places::changed);
    connect(&m_drives, &Drives::mounted, this, &Places::opened);
    connect(&m_drives, &Drives::failed, this, &Places::failed);
    connect(&m_network, &Network::changed, this, &Places::changed);
    connect(&m_network, &Network::opened, this, &Places::opened);
    connect(&m_network, &Network::failed, this, &Places::failed);
    connect(&m_network, &Network::wantsPassword, this, &Places::wantsPassword);
}

QStringList Places::favourites() const {
    const QSettings s;
    if (s.contains("favourites"))
        return s.value("favourites").toStringList();
    QStringList all{QDir::homePath()};                         // the first time
    for (const auto& [where, glyph] : USUAL)
        if (const auto path = QStandardPaths::writableLocation(where); path != QDir::homePath() && !all.contains(path))
            all << path;
    return all;
}

QVariantList Places::sections() const {
    QVariantList mine{row("recent:", "Recents", "clock", "recent:")}, places{row("/", "Computer", "hard-drive", "/")}, net, searches, tags;
    for (const auto& path : favourites())
        if (QFileInfo(path).isDir())                           // on a disk that is not there now it stays, unseen
            mine << row(path, path == QDir::homePath() ? QStringLiteral("Home") : QFileInfo(path).fileName(), glyphOf(path), path, {{"own", true}});
    for (const auto& d : m_drives.all())
        places << row(d.id, d.name, d.glyph, d.mount, {{"ejects", d.ejects}});
    places << row("trash:", "Trash", "trash-2", "trash:");
    for (const auto& r : m_network.all())
        net << row(r.uri, r.name, r.uri.startsWith("mtp:") || r.uri.startsWith("gphoto2:") || r.uri.startsWith("afc:") ? "smartphone" : "server", "", {{"ejects", r.mounted}});
    const auto kept = QSettings().value("searches").toList();
    for (const auto& s : kept)
        searches << row(s.toMap()["location"].toString(), s.toMap()["name"].toString(), "folder-search", s.toMap()["location"].toString(), {{"search", true}});
    for (const auto& c : Tags::colours())
        tags << row("tag:" + c.toMap()["name"].toString(), c.toMap()["name"].toString(), "circle", "tag:" + c.toMap()["name"].toString(), {{"tint", c.toMap()["colour"]}});
    QVariantList all;
    for (const auto& [id, title, rows] : {std::tuple{"favourites", "Favourites", mine}, {"places", "Locations", places}, {"network", "Network", net}, {"searches", "Smart Folders", searches}, {"tags", "Tags", tags}})
        if (!rows.isEmpty())
            all << QVariantMap{{"id", id}, {"title", title}, {"rows", rows}};
    return all;
}

void Places::open(const QString& id) { id.contains("://") ? m_network.open(id) : m_drives.mount(id); }
void Places::eject(const QString& id) { id.contains("://") ? m_network.leave(id) : m_drives.eject(id); }

void Places::addFavourite(const QString& path, int at) {
    auto all = favourites();
    all.removeAll(path);
    all.insert(at < 0 || at > all.size() ? all.size() : at, path);
    QSettings().setValue("favourites", all);
    emit changed();
}
void Places::dropFavourite(const QString& path) {
    auto all = favourites();
    all.removeAll(path);
    QSettings().setValue("favourites", all);
    emit changed();
}

void Places::save(const QString& name, const QString& location) {
    forget(location);
    QSettings s;
    s.setValue("searches", s.value("searches").toList() << QVariantMap{{"name", name}, {"location", location}});
    emit changed();
}
void Places::forget(const QString& location) {
    QSettings s;
    auto      all = s.value("searches").toList();
    all.removeIf([&](const QVariant& v) { return v.toMap()["location"].toString() == location; });
    s.setValue("searches", all);
    emit changed();
}
