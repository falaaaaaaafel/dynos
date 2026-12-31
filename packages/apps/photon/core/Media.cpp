#include "Media.hpp"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QUrl>
#include <algorithm>
#include <cmath>

namespace {
    const QStringList FILMS{"mp4", "m4v", "mov", "mkv", "webm", "avi", "mpg", "mpeg", "m2v", "ts", "m2ts", "mts", "vob", "ogv", "wmv", "asf", "flv", "f4v", "3gp", "3g2", "mxf", "divx", "y4m", "gif", "apng", "nut", "rmvb", "dv"};
    const QStringList SOUNDS{"mp3", "m4a", "m4b", "aac", "flac", "wav", "ogg", "oga", "opus", "aiff", "aif", "aifc", "wma", "alac", "ape", "wv", "mka", "ac3", "eac3", "dts", "amr", "caf", "au", "mpc", "tta", "spx", "mid"};
    const QStringList LISTS{"m3u", "m3u8", "pls", "xspf"};
    const QStringList WORDS{"srt", "ass", "ssa", "vtt", "sub", "sup", "smi", "ttml", "lrc"};
    const QStringList SCHEMES{"http", "https", "rtsp", "rtsps", "rtmp", "rtmps", "rtp", "udp", "tcp", "srt", "mms", "mmsh", "ftp", "sftp", "smb"};
    QString ending(const QString& path) { return QFileInfo(path).suffix().toLower(); }
}

bool Media::isFilm(const QString& path) { return FILMS.contains(ending(path)); }
bool Media::isSound(const QString& path) { return SOUNDS.contains(ending(path)); }
bool Media::isList(const QString& path) { return LISTS.contains(ending(path)); }
bool Media::isWords(const QString& path) { return WORDS.contains(ending(path)); }

bool Media::isAddress(const QString& what) {
    static const QRegularExpression scheme("^[A-Za-z][A-Za-z0-9+.-]*://");
    return scheme.match(what).hasMatch() && !what.startsWith("file:", Qt::CaseInsensitive);
}

QString Media::wrongAddress(const QString& what) {
    const auto text = what.trimmed();
    if (text.isEmpty())
        return "Type the address of a film or a song.";
    if (!isAddress(text))
        return "An address begins with http://, https://, rtsp:// or the like.";
    const QUrl url(text, QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty())
        return "This address has a mistake in it.";
    if (!SCHEMES.contains(url.scheme().toLower()))
        return QStringLiteral("Photon does not know %1:// addresses.").arg(url.scheme());
    return {};
}

bool Media::before(const QString& a, const QString& b) {
    qsizetype i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i].isDigit() && b[j].isDigit()) {                // numbers by their value: the longer one is larger, zeros in front aside
            while (i < a.size() && a[i] == u'0') ++i;
            while (j < b.size() && b[j] == u'0') ++j;
            qsizetype m = i, n = j;
            while (m < a.size() && a[m].isDigit()) ++m;
            while (n < b.size() && b[n].isDigit()) ++n;
            if (m - i != n - j)
                return m - i < n - j;
            for (; i < m; ++i, ++j)
                if (a[i] != b[j])
                    return a[i] < b[j];
        } else {
            const auto x = a[i].toCaseFolded(), y = b[j].toCaseFolded();
            if (x != y)
                return x < y;
            ++i, ++j;
        }
    }
    return a.size() - i < b.size() - j;
}

QStringList Media::in(const QString& folder) {
    QStringList all;
    for (const auto& name : QDir(folder).entryList(QDir::Files | QDir::Readable))
        if (isFilm(name) || isSound(name))
            all << name;
    std::sort(all.begin(), all.end(), before);
    for (auto& name : all)
        name = QDir(folder).filePath(name);
    return all;
}

QStringList Media::filter(const char* kind) {
    const QByteArray k(kind);
    QStringList      all;
    for (const auto& e : k == "film" ? FILMS : k == "sound" ? SOUNDS : k == "words" ? WORDS : FILMS + SOUNDS + LISTS)
        all << "*." + e;
    return all;
}

QString Media::place(const QString& path) {
    const auto folder = QFileInfo(path).path(), home = QDir::homePath();
    return folder == home || folder.startsWith(home + '/') ? '~' + folder.mid(home.size()) : folder;
}
QString Media::name(const QString& what) {
    if (isAddress(what)) {
        const QUrl url(what);
        const auto last = url.fileName();
        return last.isEmpty() ? url.host() : last;
    }
    const QFileInfo info(what);
    return info.completeBaseName().isEmpty() ? info.fileName() : info.completeBaseName();
}

QString Media::clock(double seconds, int digits) {
    if (!std::isfinite(seconds))
        return "–:––";
    const auto   minus = seconds < 0 ? QStringLiteral("−") : QString();
    const double unit  = std::pow(10, digits);
    const qint64 all   = qint64(std::floor(std::abs(seconds) * unit + 1e-6)), whole = all / qint64(unit);
    const qint64 h = whole / 3600, m = whole / 60 % 60, s = whole % 60;
    auto         text = h ? QStringLiteral("%1:%2:%3").arg(h).arg(m, 2, 10, QChar(u'0')).arg(s, 2, 10, QChar(u'0')) : QStringLiteral("%1:%2").arg(m).arg(s, 2, 10, QChar(u'0'));
    if (digits)
        text += '.' + QStringLiteral("%1").arg(all % qint64(unit), digits, 10, QChar(u'0'));
    return minus + text;
}

double Media::seconds(const QString& given, double whole, double now) {
    auto       text  = given.trimmed().replace(u',', u'.').replace(u'−', u'-');
    const bool ahead = text.startsWith('+'), back = text.startsWith('-');
    if (ahead || back)
        text.remove(0, 1);
    static const QRegularExpression percent("^(\\d+(?:\\.\\d+)?)\\s*%$"), time("^(?:(?:(\\d+):)?(\\d+):)?(\\d+(?:\\.\\d*)?)$");
    double                          t = -1;
    if (const auto m = percent.match(text); m.hasMatch())
        t = m.captured(1).toDouble() / 100 * whole;
    else if (const auto n = time.match(text); n.hasMatch())
        t = n.captured(1).toDouble() * 3600 + n.captured(2).toDouble() * 60 + n.captured(3).toDouble();
    if (t < 0)
        return -1;
    t = ahead ? now + t : back ? now - t : t;
    return std::clamp(t, 0., std::max(whole, 0.));
}

QString Media::size(double bytes) {
    static const char* const units[] = {"bytes", "KB", "MB", "GB", "TB"};
    int                      u       = 0;
    for (; bytes >= 999.5 && u < 4; ++u)
        bytes /= 1000;
    return QStringLiteral("%1 %2").arg(bytes, 0, 'f', u < 2 || bytes >= 99.95 ? 0 : 1).arg(units[u]);
}

QString Media::rate(double bits) {
    return bits < 1 ? QStringLiteral("–") : bits < 999'500 ? QStringLiteral("%1 kbit/s").arg(bits / 1e3, 0, 'f', 0) : QStringLiteral("%1 Mbit/s").arg(bits / 1e6, 0, 'f', 1);
}

QString Media::ratio(double wide, double high) {
    if (wide <= 0 || high <= 0)
        return "–";
    const double r = wide / high;
    for (const auto& [w, h] : {std::pair{16, 9}, {4, 3}, {1, 1}, {9, 16}, {3, 2}, {16, 10}, {3, 4}, {21, 9}, {5, 4}})
        if (std::abs(r - double(w) / h) < 0.006 * r)
            return QStringLiteral("%1:%2").arg(w).arg(h);
    return QStringLiteral("%1:1").arg(r, 0, 'f', 2);
}

QString Media::safeName(const QString& text) {
    static const QRegularExpression bad("[/\\x00-\\x1f\\x7f]+");
    auto                            name = text.trimmed();
    name.replace(bad, " ");
    while (name.startsWith('.'))
        name.remove(0, 1);
    while (name.toUtf8().size() > 200)                         // a name has 255 bytes, and there may come a number and an ending
        name.chop(1);
    return name.trimmed().isEmpty() ? QStringLiteral("Film") : name.trimmed();
}

QString Media::freeName(const QString& folder, const QString& base, const QString& end) {
    const auto dot  = end.isEmpty() ? QString() : '.' + end;
    auto       path = folder + '/' + base + dot;
    for (int n = 2; QFileInfo::exists(path) || QFileInfo(path).isSymLink(); ++n)
        path = folder + '/' + base + ' ' + QString::number(n) + dot;
    return path;
}
