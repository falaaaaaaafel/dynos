#include "Exif.hpp"

#include <QSet>
#include <QtEndian>
#include <array>
#include <cmath>
#include <functional>
#include <zlib.h>

namespace {
    using Exif::Fact;
    using Exif::Part;
    using Exif::Told;

    struct Block {                                             // a TIFF block, read with its own byte order
        const QByteArray& b;
        bool              big;
        bool      has(quint64 at, quint64 n) const { return at <= quint64(b.size()) && n <= quint64(b.size()) - at; }
        quint32   u16(quint64 at) const { return !has(at, 2) ? 0 : big ? qFromBigEndian<quint16>(b.constData() + at) : qFromLittleEndian<quint16>(b.constData() + at); }
        quint32   u32(quint64 at) const { return !has(at, 4) ? 0 : big ? qFromBigEndian<quint32>(b.constData() + at) : qFromLittleEndian<quint32>(b.constData() + at); }
    };
    struct Entry { quint32 tag, type, count; quint64 data, at; };

    constexpr int SIZES[] = {0, 1, 1, 2, 4, 8, 1, 1, 2, 4, 8, 4, 8};
    // All entries of a directory; what does not fit into the block is left out. Returns where the next one is.
    quint32 each(const Block& t, quint64 at, const std::function<void(const Entry&)>& with) {
        const quint32 n = t.u16(at);
        if (!t.has(at + 2, quint64(n) * 12) || n > 4096)
            return 0;
        for (quint32 i = 0; i < n; ++i) {
            const quint64 p = at + 2 + i * 12;
            Entry         e{t.u16(p), t.u16(p + 2), t.u32(p + 4), 0, p};
            if (e.type == 0 || e.type > 12)
                continue;
            const quint64 bytes = quint64(e.count) * quint64(SIZES[e.type]);
            e.data              = bytes <= 4 ? p + 8 : t.u32(p + 8);
            if (t.has(e.data, bytes))
                with(e);
        }
        return t.u32(at + 2 + quint64(n) * 12);
    }
    double number(const Block& t, const Entry& e, quint32 i = 0) {
        if (i >= e.count)
            return 0;
        const auto rational = [&](quint64 at, bool sign) { const quint32 a = t.u32(at), b = t.u32(at + 4); return b ? (sign ? double(qint32(a)) / double(qint32(b)) : double(a) / double(b)) : 0.; };
        switch (e.type) {
            case 1: case 7: return uchar(t.b[qsizetype(e.data + i)]);
            case 3: return t.u16(e.data + i * 2);
            case 4: return t.u32(e.data + i * 4);
            case 5: return rational(e.data + i * 8, false);
            case 8: return qint16(t.u16(e.data + i * 2));
            case 9: return qint32(t.u32(e.data + i * 4));
            case 10: return rational(e.data + i * 8, true);
            default: return 0;
        }
    }
    QString words(const Block& t, const Entry& e) {
        auto s = QString::fromUtf8(t.b.mid(qsizetype(e.data), qMin<qsizetype>(e.count, 1000)));
        if (const auto end = s.indexOf(QChar(0)); end >= 0)
            s.truncate(end);
        s.removeIf([](QChar c) { return !c.isPrint(); });
        return s.trimmed();
    }
    QString neat(double v, int most = 1) {
        auto s = QString::number(v, 'f', most);
        while (s.contains('.') && (s.endsWith('0') || s.endsWith('.'))) {
            const bool dot = s.endsWith('.');
            s.chop(1);
            if (dot) break;
        }
        return s;
    }
    bool ordered(const QByteArray& b) { return b.size() >= 8 && ((b.startsWith("II") && b[2] == 42 && b[3] == 0) || (b.startsWith("MM") && b[2] == 0 && b[3] == 42)); }

    // ---- the containers ------------------------------------------------------------------------------------------------------
    quint32 be32(const QByteArray& b, qsizetype at) { return at >= 0 && at + 4 <= b.size() ? qFromBigEndian<quint32>(b.constData() + at) : 0; }
    quint32 le32(const QByteArray& b, qsizetype at) { return at >= 0 && at + 4 <= b.size() ? qFromLittleEndian<quint32>(b.constData() + at) : 0; }
    quint32 be16(const QByteArray& b, qsizetype at) { return at >= 0 && at + 2 <= b.size() ? qFromBigEndian<quint16>(b.constData() + at) : 0; }
    bool    isJpeg(const QByteArray& b) { return b.size() > 4 && uchar(b[0]) == 0xff && uchar(b[1]) == 0xd8; }
    bool    isPng(const QByteArray& b) { return b.startsWith("\x89PNG\r\n\x1a\n"); }
    bool    isWebp(const QByteArray& b) { return b.size() > 12 && b.startsWith("RIFF") && b.mid(8, 4) == "WEBP"; }

    struct Piece { int kind; qsizetype from, size; };          // with its header
    QList<Piece> segments(const QByteArray& b) {               // of a JPEG, up to the picture itself, which is the last one
        QList<Piece> all;
        qsizetype    at = 2;
        while (at + 4 <= b.size() && uchar(b[at]) == 0xff) {
            const int kind = uchar(b[at + 1]);
            if (kind == 0xff) { ++at; continue; }
            if (kind == 0xda || kind == 0xd9)
                break;
            const qsizetype n = qsizetype(be16(b, at + 2)) + 2;
            if (n < 4 || at + n > b.size())
                break;
            all << Piece{kind, at, n};
            at += n;
        }
        all << Piece{0xda, at, b.size() - at};
        return all;
    }
    QList<Piece> chunks(const QByteArray& b) {                 // of a PNG; kind is the name
        QList<Piece> all;
        for (qsizetype at = 8; at + 12 <= b.size();) {
            const qsizetype n = qsizetype(be32(b, at)) + 12;
            if (n > b.size() - at)
                break;
            all << Piece{int(be32(b, at + 4)), at, n};
            at += n;
        }
        return all;
    }
    QList<Piece> riff(const QByteArray& b) {
        QList<Piece> all;
        for (qsizetype at = 12; at + 8 <= b.size();) {
            const qsizetype n = qsizetype(le32(b, at + 4)), whole = 8 + n + (n & 1);
            if (n > b.size() - at - 8)
                break;
            all << Piece{int(be32(b, at)), at, qMin(whole, b.size() - at)};
            at += whole;
        }
        return all;
    }
    constexpr int tag(const char (&s)[5]) { return int(quint32(uchar(s[0])) << 24 | quint32(uchar(s[1])) << 16 | quint32(uchar(s[2])) << 8 | uchar(s[3])); }

    // ISO base media: HEIC and AVIF keep it as an item, whose place is in the box "iloc"; JPEG XL as a box of its own.
    Part inBoxes(const QByteArray& b) {
        struct Box { quint32 kind; qsizetype from, to; };
        const auto list = [&](qsizetype at, qsizetype end) {
            QList<Box> all;
            while (at + 8 <= end && all.size() < 4096) {
                quint64   n    = be32(b, at);
                qsizetype head = 8;
                if (n == 1) { n = quint64(be32(b, at + 8)) << 32 | be32(b, at + 12); head = 16; }
                if (n == 0) n = quint64(end - at);
                if (n < quint64(head) || n > quint64(end - at))
                    break;
                all << Box{be32(b, at + 4), at + head, at + qsizetype(n)};
                at += qsizetype(n);
            }
            return all;
        };
        const auto block = [&](qsizetype from, qsizetype to) -> Part { // four bytes say how far on it starts
            const quint64 skip = be32(b, from), at = quint64(from) + 4 + skip;
            return at + 8 <= quint64(to) && to <= b.size() ? Part{qsizetype(at), to - qsizetype(at)} : Part{};
        };
        for (const auto& top : list(0, b.size())) {
            if (top.kind == quint32(tag("Exif")))
                return block(top.from, top.to);
            if (top.kind != quint32(tag("meta")))
                continue;
            quint32 wanted = 0;
            bool    found  = false;
            const auto inner = list(top.from + 4, top.to);
            for (const auto& i : inner)
                if (i.kind == quint32(tag("iinf"))) {
                    const int  version = i.from < b.size() ? uchar(b[i.from]) : 0;
                    for (const auto& e : list(i.from + (version ? 8 : 6), i.to)) {
                        const int v = e.from < b.size() ? uchar(b[e.from]) : 0;
                        if (e.kind != quint32(tag("infe")) || v < 2)
                            continue;
                        const qsizetype type = e.from + 4 + (v == 2 ? 2 : 4) + 2;
                        if (be32(b, type) == quint32(tag("Exif"))) { wanted = v == 2 ? be16(b, e.from + 4) : be32(b, e.from + 4); found = true; }
                    }
                }
            for (const auto& i : inner)
                if (found && i.kind == quint32(tag("iloc")) && i.to - i.from > 8) {
                    const int  version = uchar(b[i.from]), sizes = int(be16(b, i.from + 4)), offsetSize = sizes >> 12, lengthSize = (sizes >> 8) & 15, baseSize = (sizes >> 4) & 15, indexSize = version ? sizes & 15 : 0;
                    qsizetype  at = i.from + 6;
                    const auto take = [&](int n) -> quint64 { quint64 v = 0; for (int k = 0; k < n; ++k) v = v << 8 | (at + k < i.to ? uchar(b[at + k]) : 0); at += n; return v; };
                    const quint64 items = take(version < 2 ? 2 : 4);
                    for (quint64 k = 0; k < items && at < i.to; ++k) {
                        const quint64 id = take(version < 2 ? 2 : 4), method = version ? take(2) & 15 : 0;
                        take(2);
                        const quint64 base = take(baseSize), extents = take(2);
                        for (quint64 e = 0; e < extents && at < i.to; ++e) {
                            take(indexSize);
                            const quint64 offset = base + take(offsetSize), length = take(lengthSize);
                            if (id == wanted && method == 0 && extents == 1 && offset <= quint64(b.size()) && length <= quint64(b.size()) - offset)
                                return block(qsizetype(offset), qsizetype(offset + length));
                        }
                    }
                }
        }
        return {};
    }

    quint32    crc(const QByteArray& b) { return quint32(::crc32(0, reinterpret_cast<const Bytef*>(b.constData()), uInt(b.size()))); }
    QByteArray big(quint32 v) { QByteArray b(4, 0); qToBigEndian(v, b.data()); return b; }
    QByteArray little(quint32 v) { QByteArray b(4, 0); qToLittleEndian(v, b.data()); return b; }
    QByteArray chunk(const QByteArray& name, const QByteArray& data) { return big(quint32(data.size())) + name + data + big(crc(name + data)); }
    QByteArray riffed(const QByteArray& inside) { return "RIFF" + little(quint32(inside.size() + 4)) + "WEBP" + inside; }

    void set16(QByteArray& b, qsizetype at, quint16 v, bool isBig) { isBig ? qToBigEndian(v, b.data() + at) : qToLittleEndian(v, b.data() + at); }
    void set32(QByteArray& b, qsizetype at, quint32 v, bool isBig) { isBig ? qToBigEndian(v, b.data() + at) : qToLittleEndian(v, b.data() + at); }
}

Exif::Part Exif::find(const QByteArray& b) {
    if (isJpeg(b)) {
        for (const auto& s : segments(b))
            if (s.kind == 0xe1 && b.mid(s.from + 4, 6) == QByteArray("Exif\0\0", 6))
                return {s.from + 10, s.size - 10};
        return {};
    }
    if (isPng(b)) {
        for (const auto& c : chunks(b))
            if (c.kind == tag("eXIf"))
                return {c.from + 8, c.size - 12};
        return {};
    }
    if (isWebp(b)) {
        for (const auto& c : riff(b))
            if (c.kind == tag("EXIF")) {
                const qsizetype skip = b.mid(c.from + 8, 6) == QByteArray("Exif\0\0", 6) ? 6 : 0;
                return {c.from + 8 + skip, qsizetype(le32(b, c.from + 4)) - skip};
            }
        return {};
    }
    if (ordered(b))
        return {0, b.size()};
    return b.size() > 12 && (b.mid(4, 4) == "ftyp" || b.mid(4, 4) == "JXL ") ? inBoxes(b) : Part{};
}
QByteArray Exif::block(const QByteArray& file) {
    const auto p = find(file);
    return p.there() && p.size > 8 && !ordered(file) ? file.mid(p.from, p.size) : QByteArray();
}

Exif::Told Exif::read(const QByteArray& file) {
    const auto p = find(file);
    auto       t = p.there() && p.size > 8 ? readBlock(p.from == 0 ? file : file.mid(p.from, p.size)) : Told{};
    if (isJpeg(file))
        for (const auto& s : segments(file))
            t.hasMore |= s.kind == 0xe1 || s.kind == 0xed || s.kind == 0xfe;
    else if (isPng(file))
        for (const auto& c : chunks(file))
            t.hasMore |= c.kind == tag("eXIf") || c.kind == tag("tEXt") || c.kind == tag("iTXt") || c.kind == tag("zTXt") || c.kind == tag("tIME");
    else if (isWebp(file))
        for (const auto& c : riff(file))
            t.hasMore |= c.kind == tag("EXIF") || c.kind == tag("XMP ");
    else
        t.hasMore = p.there() && !ordered(file);
    return t;
}

Exif::Told Exif::readBlock(const QByteArray& tiff) {
    Told told;
    if (!ordered(tiff))
        return told;
    const Block t{tiff, tiff[0] == 'M'};
    quint32     exif = 0, place = 0;
    QString     make, model, lens, north, east;
    double      lat = 0, lon = 0, alt = 0, below = 0, facing = -1;
    bool        hasLat = false, hasLon = false, hasAlt = false;
    const auto  say = [&](const char* group, const char* name, const QString& value) { if (!value.isEmpty()) told.facts << Fact{QString::fromLatin1(group), QString::fromLatin1(name), value}; };
    const auto  when = [&](const Entry& e) { auto s = words(t, e); if (s.size() >= 10 && s[4] == ':' && s[7] == ':') s[4] = s[7] = '-'; return s.startsWith("0000") ? QString() : s; };
    each(t, t.u32(4), [&](const Entry& e) {
        switch (e.tag) {
            case 0x010f: make = words(t, e); break;
            case 0x0110: model = words(t, e); break;
            case 0x0112: told.orientation = int(number(t, e)); break;
            case 0x0131: say("picture", "Software", words(t, e)); break;
            case 0x010e: say("picture", "Description", words(t, e)); break;
            case 0x013b: say("picture", "Artist", words(t, e)); break;
            case 0x8298: say("picture", "Copyright", words(t, e)); break;
            case 0x8769: exif = quint32(number(t, e)); break;
            case 0x8825: place = quint32(number(t, e)); break;
            default: break;
        }
    });
    if (told.orientation < 1 || told.orientation > 8)
        told.orientation = 1;
    if (!model.isEmpty())
        say("camera", "Camera", make.isEmpty() || model.startsWith(make, Qt::CaseInsensitive) ? model : make + ' ' + model);
    else
        say("camera", "Camera", make);
    if (exif)
        each(t, exif, [&](const Entry& e) {
            const double v = number(t, e);
            switch (e.tag) {
                case 0x9003: say("camera", "Date Taken", when(e)); break;
                case 0xa434: lens = words(t, e); say("camera", "Lens", lens); break;
                case 0x829a: if (v > 0) say("camera", "Exposure", v >= 0.4 ? neat(v) + " s" : "1/" + QString::number(std::lround(1 / v)) + " s"); break;
                case 0x829d: if (v > 0) say("camera", "Aperture", QStringLiteral("f/") + neat(v)); break;
                case 0x8827: if (v > 0) say("camera", "ISO", QString::number(v)); break;
                case 0x9204: say("camera", "Exposure Bias", v == 0 ? QStringLiteral("0 EV") : (v > 0 ? "+" : QStringLiteral("−")) + neat(std::abs(v), 2) + " EV"); break;
                case 0x920a: if (v > 0) say("camera", "Focal Length", neat(v) + " mm"); break;
                case 0xa405: if (v > 0) say("camera", "35 mm Equivalent", neat(v) + " mm"); break;
                case 0x9209: say("camera", "Flash", int(v) & 1 ? "Fired" : "Off"); break;
                case 0x9207: { static const char* const names[] = {"", "Average", "Center-weighted", "Spot", "Multi-spot", "Pattern", "Partial"}; if (v >= 1 && v <= 6) say("camera", "Metering", names[int(v)]); break; }
                case 0x8822: { static const char* const names[] = {"", "Manual", "Program", "Aperture Priority", "Shutter Priority", "Creative", "Action", "Portrait", "Landscape"}; if (v >= 1 && v <= 8) say("camera", "Exposure Mode", names[int(v)]); break; }
                case 0xa403: say("camera", "White Balance", v == 0 ? "Automatic" : "Manual"); break;
                case 0xa001: say("picture", "Color Space", v == 1 ? "sRGB" : v == 0xffff ? "Uncalibrated" : ""); break;
                default: break;
            }
        });
    if (place)
        each(t, place, [&](const Entry& e) {
            const auto degrees = [&] { return number(t, e, 0) + number(t, e, 1) / 60 + number(t, e, 2) / 3600; };
            switch (e.tag) {
                case 1: north = words(t, e); break;
                case 2: lat = degrees(); hasLat = e.count >= 1; break;
                case 3: east = words(t, e); break;
                case 4: lon = degrees(); hasLon = e.count >= 1; break;
                case 5: below = number(t, e); break;
                case 6: alt = number(t, e); hasAlt = true; break;
                case 17: facing = number(t, e); break;
                default: break;
            }
        });
    if (hasLat && hasLon && lat <= 90 && lon <= 180 && (lat != 0 || lon != 0)) {
        told.placed    = true;
        told.latitude  = north.startsWith('S') ? -lat : lat;
        told.longitude = east.startsWith('W') ? -lon : lon;
        told.altitude  = below == 1 ? -alt : alt;
        say("place", "Coordinates", coordinates(told.latitude, told.longitude));
        say("place", "Decimal Degrees", QString::number(told.latitude, 'f', 6) + ", " + QString::number(told.longitude, 'f', 6));
        if (hasAlt)
            say("place", "Altitude", neat(told.altitude) + " m");
        if (facing >= 0 && facing <= 360)
            say("place", "Direction", neat(facing) + QStringLiteral("°"));
    }
    return told;
}

QString Exif::coordinates(double latitude, double longitude) {
    const auto one = [](double v, const char* plus, const char* minus) {
        const double a = std::round(std::abs(v) * 36000) / 36000;
        const int    d = int(a + 1e-9), m = int((a - d) * 60 + 1e-7);
        return QStringLiteral("%1°%2'%3\" %4").arg(d).arg(m, 2, 10, QChar('0')).arg(std::max(0., (a - d - m / 60.) * 3600), 4, 'f', 1, QChar('0')).arg(QLatin1String(v < 0 ? minus : plus));
    };
    return one(latitude, "N", "S") + ", " + one(longitude, "E", "W");
}

QByteArray Exif::clean(QByteArray tiff, bool keepPlace) {
    if (!ordered(tiff))
        return {};
    const bool isBig = tiff[0] == 'M';
    quint32    place = 0;
    qsizetype  pointer = -1, turn = -1;
    quint64    first = 0;
    {
        const Block t{tiff, isBig};
        first = t.u32(4);
        each(t, first, [&](const Entry& e) {
            if (e.tag == 0x0112) turn = qsizetype(e.at);
            if (e.tag == 0x8825) { place = quint32(number(t, e)); pointer = qsizetype(e.at); }
        });
    }
    if (turn >= 0) {
        set16(tiff, turn + 2, 3, isBig);
        set32(tiff, turn + 4, 1, isBig);
        set16(tiff, turn + 8, 1, isBig);
        set16(tiff, turn + 10, 0, isBig);
    }
    // The small picture in the next directory shows what was there before: its bytes go, and the way to it.
    const Block  t{tiff, isBig};
    const quint64 next = first + 2 + quint64(t.u16(first)) * 12;
    if (const quint32 second = t.u32(next)) {
        quint32 from = 0, size = 0;
        each(t, second, [&](const Entry& e) { if (e.tag == 0x0201) from = quint32(number(t, e)); if (e.tag == 0x0202) size = quint32(number(t, e)); });
        if (from && t.has(from, size))
            std::fill_n(tiff.data() + from, size, '\0');
        set32(tiff, qsizetype(next), 0, isBig);
    }
    if (!keepPlace && pointer >= 0) {
        QList<std::pair<quint64, quint64>> spots;
        const Block u{tiff, isBig};
        each(u, place, [&](const Entry& e) { spots << std::pair{e.data, quint64(e.count) * quint64(SIZES[e.type])} << std::pair{e.at, quint64(12)}; });
        for (const auto& [from, size] : spots)
            std::fill_n(tiff.data() + from, size, '\0');
        if (u.has(place, 2))
            set16(tiff, qsizetype(place), 0, isBig);
        set16(tiff, pointer, 0xea1c, isBig);                   // Microsoft's tag for padding: the entry itself has to stay, for they are in order and counted
        set16(tiff, pointer + 2, 4, isBig);
        set32(tiff, pointer + 4, 1, isBig);
        set32(tiff, pointer + 8, 0, isBig);
    }
    return tiff;
}

QByteArray Exif::without(const QByteArray& b, bool onlyPlace) {
    // The picture's own orientation is not told by anything else: it stays, in a block that says nothing but that.
    const int  turn = read(b).orientation;
    QByteArray upright;
    if (turn != 1) {
        upright = QByteArray("MM\0\x2a\0\0\0\x08\0\x01\x01\x12\0\x03\0\0\0\x01\0\0\0\0\0\0\0\0", 26);
        upright[19] = char(turn);
    }
    const auto less = [&](const QByteArray& block) {
        auto c = clean(block, false);
        if (turn != 1 && !c.isEmpty()) {                       // clean() turned it upright, but the pixels are not
            const Block t{c, c[0] == 'M'};
            qsizetype   at = -1;
            each(t, t.u32(4), [&](const Entry& e) { if (e.tag == 0x0112) at = qsizetype(e.at); });
            if (at >= 0)
                set16(c, at + 8, quint16(turn), c[0] == 'M');
        }
        return c;
    };
    if (isJpeg(b)) {
        QByteArray out = b.left(2);
        if (!onlyPlace && !upright.isEmpty())
            out += QByteArray("\xff\xe1", 2) + big(quint32(upright.size() + 8)).right(2) + QByteArray("Exif\0\0", 6) + upright;
        for (const auto& s : segments(b)) {
            const auto name = b.mid(s.from + 4, 30);
            const bool exif = s.kind == 0xe1 && name.startsWith(QByteArray("Exif\0\0", 6));
            if (onlyPlace && exif) {
                const auto c = less(b.mid(s.from + 10, s.size - 10));
                if (!c.isEmpty())
                    out += b.mid(s.from, 10) + c;
                continue;
            }
            // Kept: colour profile (APP2 ICC_PROFILE), JFIF, Adobe's word on colours. Gone: Exif, XMP (it may hold the place too), IPTC, comments, makers' own.
            const bool stays = !(s.kind >= 0xe0 && s.kind <= 0xef) && s.kind != 0xfe;
            if (stays || s.kind == 0xe0 || s.kind == 0xee || (s.kind == 0xe2 && name.startsWith("ICC_PROFILE")) || (onlyPlace && s.kind != 0xe1))
                out += b.mid(s.from, s.size);
        }
        return out;
    }
    if (isPng(b)) {
        QByteArray out = b.left(8);
        for (const auto& c : chunks(b)) {
            if (c.kind == tag("eXIf")) {
                if (onlyPlace)
                    out += chunk("eXIf", less(b.mid(c.from + 8, c.size - 12)));
                else if (!upright.isEmpty())
                    out += chunk("eXIf", upright);
            } else if (c.kind == tag("iTXt") && onlyPlace && !b.mid(c.from + 8, 17).startsWith("XML:com.adobe.xmp"))
                out += b.mid(c.from, c.size);
            else if (c.kind != tag("tEXt") && c.kind != tag("zTXt") && c.kind != tag("iTXt") && c.kind != tag("tIME"))
                out += b.mid(c.from, c.size);
            else if (onlyPlace && c.kind != tag("iTXt"))
                out += b.mid(c.from, c.size);
        }
        return out;
    }
    if (isWebp(b)) {
        QByteArray inside;
        for (const auto& c : riff(b)) {
            if (c.kind == tag("XMP "))
                continue;
            if (c.kind == tag("EXIF")) {
                const auto p = find(b);
                const auto n = onlyPlace ? less(b.mid(p.from, p.size)) : upright;
                if (!n.isEmpty())
                    inside += "EXIF" + little(quint32(n.size())) + n + QByteArray(n.size() & 1, 0);
                continue;
            }
            auto piece = b.mid(c.from, c.size);
            if (c.kind == tag("VP8X") && piece.size() > 8)     // which parts there are: bit 2 XMP, bit 3 Exif
                piece[8] = char(piece[8] & ~(0x04 | (onlyPlace || !upright.isEmpty() ? 0 : 0x08)));
            inside += piece;
        }
        return riffed(inside);
    }
    return {};
}

QByteArray Exif::with(const QByteArray& b, QByteArray tiff, int width, int height) {
    if (!ordered(tiff) || tiff.size() > 60000)                 // a segment of a JPEG holds no more
        return b;
    {
        const bool  isBig = tiff[0] == 'M';
        const Block t{tiff, isBig};
        quint32     exif = 0;
        QList<std::pair<Entry, quint32>> sizes;
        each(t, t.u32(4), [&](const Entry& e) { if (e.tag == 0x8769) exif = quint32(number(t, e)); });
        if (exif)
            each(t, exif, [&](const Entry& e) { if (e.tag == 0xa002 || e.tag == 0xa003) sizes << std::pair{e, quint32(e.tag == 0xa002 ? width : height)}; });
        for (const auto& [e, v] : sizes) {
            set16(tiff, qsizetype(e.at + 2), 4, isBig);
            set32(tiff, qsizetype(e.at + 4), 1, isBig);
            set32(tiff, qsizetype(e.at + 8), v, isBig);
        }
    }
    if (isJpeg(b)) {
        const auto      all = segments(b);
        const qsizetype at  = !all.isEmpty() && all[0].kind == 0xe0 ? all[0].from + all[0].size : 2;
        return b.left(at) + QByteArray("\xff\xe1", 2) + big(quint32(tiff.size() + 8)).right(2) + QByteArray("Exif\0\0", 6) + tiff + b.mid(at);
    }
    if (isPng(b)) {
        const auto all = chunks(b);
        return all.isEmpty() ? b : b.left(all[0].from + all[0].size) + chunk("eXIf", tiff) + b.mid(all[0].from + all[0].size);
    }
    if (isWebp(b)) {
        QByteArray inside, head;
        bool       clear = false;
        for (const auto& c : riff(b)) {
            if (c.kind == tag("VP8X")) { head = b.mid(c.from, c.size); continue; }
            if (c.kind == tag("EXIF")) continue;
            clear |= c.kind == tag("VP8L") && c.size > 12 && (uchar(b[c.from + 12]) >> 4 & 1);
            inside += b.mid(c.from, c.size);
        }
        if (head.isEmpty()) {
            head = "VP8X" + little(10) + QByteArray(4, 0) + little(quint32(width - 1)).left(3) + little(quint32(height - 1)).left(3);
            if (clear) head[8] = 0x10;
        }
        head[8] = char(head[8] | 0x08);
        return riffed(head + inside + "EXIF" + little(quint32(tiff.size())) + tiff + QByteArray(tiff.size() & 1, 0));
    }
    return b;
}

QByteArray Exif::held(const QByteArray& jpeg, int orientation, int width, int height, bool place, bool all) {
    if (!isJpeg(jpeg) || orientation < 1 || orientation > 8)
        return {};
    QByteArray tiff = all ? clean(block(jpeg), place) : QByteArray();
    if (tiff.size() > 50000) return {};
    if (tiff.isEmpty() && orientation != 1) tiff = QByteArray("MM\0\x2a\0\0\0\x08\0\0\0\0\0\0", 14);
    if (!tiff.isEmpty()) {
        const bool  isBig = tiff[0] == 'M';
        const Block t{tiff, isBig};
        const auto  first = t.u32(4);
        qsizetype   at = -1;
        each(t, first, [&](const Entry& e) { if (e.tag == 0x0112) at = qsizetype(e.at); });
        if (at < 0 && orientation != 1) {                      // the directory is written once more at the end with one entry more: what it points to stays where it is
            const quint32 n = t.u16(first);
            if (!t.has(first + 2, quint64(n) * 12 + 4)) return {};
            quint32 before = 0;
            while (before < n && t.u16(first + 2 + before * 12) < 0x0112) ++before;
            QByteArray own(12, 0), head(2, 0);
            set16(own, 0, 0x0112, isBig);
            set16(own, 2, 3, isBig);
            set32(own, 4, 1, isBig);
            set16(head, 0, quint16(n + 1), isBig);
            const auto from = qsizetype(first) + 2;
            const auto more = head + tiff.mid(from, before * 12) + own + tiff.mid(from + before * 12, (n - before) * 12) + QByteArray(4, 0);
            if (tiff.size() & 1) tiff += '\0';
            const auto start = tiff.size();
            tiff += more;
            set32(tiff, 4, quint32(start), isBig);
            at = start + 2 + before * 12;
        }
        if (at >= 0) set16(tiff, at + 8, quint16(orientation), isBig);
    }
    // What told about it before goes: Exif, and XMP, which may tell the place or another orientation.
    const auto from = all ? jpeg : without(jpeg, false);
    QByteArray out  = from.left(2);
    for (const auto& s : segments(from))
        if (const auto name = from.mid(s.from + 4, 30); s.kind != 0xe1 || !(name.startsWith(QByteArray("Exif\0\0", 6)) || name.startsWith("http://ns.adobe.com/x"))) out += from.mid(s.from, s.size);
    return tiff.isEmpty() ? out : with(out, tiff, width, height);
}
