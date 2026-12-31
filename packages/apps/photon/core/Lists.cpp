#include "Lists.hpp"
#include "Media.hpp"

#include <QFileInfo>
#include <QRegularExpression>
#include <QDir>
#include <QFile>
#include <QMap>
#include <QStringDecoder>
#include <QUrl>
#include <QXmlStreamReader>
#include <cmath>

bool Entry::remote() const { return Media::isAddress(path); }

namespace {
    QString resolved(QString what, const QString& folder) {
        what = what.trimmed();
        if (what.isEmpty() || Media::isAddress(what))
            return Media::wrongAddress(what).isEmpty() ? what : QString();
        if (what.startsWith("file:", Qt::CaseInsensitive))
            what = QUrl(what).toLocalFile();
        else if (what.contains('\\') && !what.contains('/'))   // written on Windows
            what.replace('\\', '/');
        return what.isEmpty() ? QString() : QDir::cleanPath(QDir(folder).absoluteFilePath(what));
    }
    QString words(const QByteArray& text) {
        QStringDecoder utf8(QStringDecoder::Utf8);
        const QString  all = utf8(text);
        return utf8.hasError() ? QString::fromLatin1(text) : all; // old lists have no Unicode
    }
}

QList<Entry> Lists::parse(const QByteArray& text, const QString& ending, const QString& folder) {
    QList<Entry> all;
    const auto   put = [&](const QString& what, const QString& title, double length) {
        if (const auto path = resolved(what, folder); !path.isEmpty() && all.size() < MOST)
            all << Entry{path, title.trimmed(), length > 0 ? length : -1};
    };
    if (ending == "xspf") {
        QXmlStreamReader xml(text);
        QString          at, title;
        double           length = -1;
        while (!xml.atEnd()) {
            const auto token = xml.readNext();
            if (token == QXmlStreamReader::StartElement && xml.name() == u"track")
                at.clear(), title.clear(), length = -1;
            else if (token == QXmlStreamReader::StartElement && xml.name() == u"location")
                at = xml.readElementText(QXmlStreamReader::SkipChildElements);
            else if (token == QXmlStreamReader::StartElement && xml.name() == u"title")
                title = xml.readElementText(QXmlStreamReader::SkipChildElements);
            else if (token == QXmlStreamReader::StartElement && xml.name() == u"duration")
                length = xml.readElementText(QXmlStreamReader::SkipChildElements).toDouble() / 1000;
            else if (token == QXmlStreamReader::EndElement && xml.name() == u"track")
                put(at.contains(':') ? at : QUrl::fromPercentEncoding(at.toUtf8()), title, length); // a whole address is taken as it is
        }
        return all;
    }
    const auto lines = words(text).split(QRegularExpression("[\r\n]+"), Qt::SkipEmptyParts);
    if (ending == "pls") {
        QMap<int, Entry> numbered;
        for (const auto& line : lines) {
            static const QRegularExpression pair("^\\s*(File|Title|Length)(\\d{1,6})\\s*=(.*)$", QRegularExpression::CaseInsensitiveOption);
            if (const auto m = pair.match(line); m.hasMatch()) {
                auto&      e    = numbered[m.captured(2).toInt()];
                const auto what = m.captured(1).toLower(), value = m.captured(3);
                what == "file" ? void(e.path = value) : what == "title" ? void(e.title = value) : void(e.length = value.toDouble());
            }
        }
        for (const auto& e : std::as_const(numbered))
            put(e.path, e.title, e.length);
        return all;
    }
    QString title;
    double  length = -1;
    for (const auto& line : lines) {
        if (line.startsWith("#EXT-X-", Qt::CaseInsensitive))   // a stream in pieces, not a list of films
            return {};
        if (line.startsWith("#EXTINF:", Qt::CaseInsensitive)) {
            const auto comma = line.indexOf(',');
            length           = line.mid(8, (comma < 0 ? line.size() : comma) - 8).section(' ', 0, 0).toDouble();
            title            = comma < 0 ? QString() : line.mid(comma + 1);
        } else if (!line.startsWith('#')) {
            put(line, title, length);
            title.clear(), length = -1;
        }
    }
    return all;
}

QList<Entry> Lists::read(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() > 8 << 20)
        return {};
    return parse(f.readAll(), QFileInfo(path).suffix().toLower(), QFileInfo(path).absolutePath());
}

QByteArray Lists::write(const QList<Entry>& all, const QString& folder) {
    QString text = "#EXTM3U\n";
    for (const auto& e : all) {
        const auto near = e.remote() ? e.path : QDir(folder).relativeFilePath(e.path);
        text += QStringLiteral("#EXTINF:%1,%2\n%3\n").arg(e.length > 0 ? std::lround(e.length) : -1).arg(QString(e.title.isEmpty() ? Media::name(e.path) : e.title).replace('\n', ' '), near.startsWith("../") ? e.path : near.startsWith('#') ? "./" + near : near);
    }
    return text.toUtf8();
}
