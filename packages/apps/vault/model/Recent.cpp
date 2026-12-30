#include "Recent.hpp"
#include "../core/Homes.hpp"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QSettings>
#include <QUrl>
#include <QXmlStreamReader>

QStringList Recent::all(int most) {
    QMap<QString, qint64> when;
    const auto            put = [&](const QString& path, qint64 at) { when[path] = qMax(when.value(path), at); };
    QFile                 f(Homes::data() + "/recently-used.xbel"); // only read: it belongs to all apps
    if (f.open(QIODevice::ReadOnly)) {
        QXmlStreamReader xml(&f);
        while (!xml.atEnd())
            if (xml.readNext() == QXmlStreamReader::StartElement && xml.name() == u"bookmark") {
                const QUrl url(xml.attributes().value("href").toString());
                if (url.isLocalFile())
                    put(url.toLocalFile(), QDateTime::fromString(xml.attributes().value("visited").toString(), Qt::ISODate).toSecsSinceEpoch());
            }
    }
    const auto own = QSettings().value("recent").toStringList(); // "seconds path"
    for (const auto& line : own)
        put(line.section(' ', 1), line.section(' ', 0, 0).toLongLong());
    QList<std::pair<qint64, QString>> order;
    for (auto it = when.begin(); it != when.end(); ++it)
        order << std::pair{-it.value(), it.key()};
    std::sort(order.begin(), order.end());
    QStringList out;
    for (const auto& [at, path] : order)
        if (out.size() < most && QFileInfo::exists(path) && !QFileInfo(path).isDir())
            out << path;
    return out;
}

void Recent::add(const QStringList& paths) {
    QSettings   s;
    auto        own = s.value("recent").toStringList();
    const auto  now = QString::number(QDateTime::currentSecsSinceEpoch());
    for (const auto& path : paths) {
        own.removeIf([&](const QString& line) { return line.section(' ', 1) == path; });
        own.prepend(now + ' ' + path);
    }
    s.setValue("recent", own.mid(0, 100));
}
