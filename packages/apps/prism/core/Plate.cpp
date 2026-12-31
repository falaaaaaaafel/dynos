#include "Plate.hpp"

#include <QBuffer>
#include <QPageLayout>
#include <QPainter>
#include <QPdfWriter>
#include <algorithm>
#include <cmath>

namespace {
    constexpr int FINE = 1200;                                 // units to an inch in Qt's writer
    QRectF whole(const QRectF& r) {
        const QPointF at(std::floor(r.left()), std::floor(r.top()));
        return {at, QSizeF(std::max(3., std::ceil(r.right() - at.x())), std::max(3., std::ceil(r.bottom() - at.y())))};
    }
    Plate::Set paint(const QList<std::pair<Plate::Cell, QList<Mark>>>& all, const QRectF& page, const Plate::Below& below) {
        Plate::Set set;
        if (all.isEmpty())
            return set;
        QBuffer buffer(&set.pdf);
        buffer.open(QIODevice::WriteOnly);
        QPdfWriter writer(&buffer);
        writer.setResolution(FINE);
        writer.setCreator("Prism");
        const auto sized = [&](const QRectF& r) { writer.setPageLayout(QPageLayout(QPageSize(r.size(), QPageSize::Point, {}, QPageSize::ExactMatch), QPageLayout::Portrait, QMarginsF(), QPageLayout::Point, QMarginsF())); };
        sized(all[0].first.area);
        QPainter p(&writer);
        for (qsizetype i = 0; i < all.size(); ++i) {
            const auto& [cell, marks] = all[i];
            if (i) {
                sized(cell.area);
                writer.newPage();
            }
            p.save();
            p.scale(FINE / 72., FINE / 72.);
            p.translate(-cell.area.topLeft());
            // Multiply is not Qt's to write: it is said in the file around this page. The colours are the same either way.
            Draw::all(p, marks, {page, below, 300 / 72., true});
            p.restore();
            set.cells << cell;
        }
        p.end();
        return set;
    }
}

bool Plate::shines(const Mark& m) { return m.kind == Mark::Highlight || m.kind == Mark::Marker; }

Plate::Set Plate::each(const QList<Mark>& marks, const QRectF& page, const Below& below) {
    QList<std::pair<Cell, QList<Mark>>> all;
    for (const auto& m : marks)
        all << std::pair{Cell{whole(m.kind == Mark::Spot ? page : m.painted()), shines(m)}, QList<Mark>{m}};
    return paint(all, page, below);
}
Plate::Set Plate::together(const QList<Mark>& marks, const QRectF& page, const Below& below) {
    QList<std::pair<Cell, QList<Mark>>> all;
    for (const auto& m : marks)
        if (all.isEmpty() || all.last().first.multiply != shines(m))
            all << std::pair{Cell{whole(page), shines(m)}, QList<Mark>{m}};
        else
            all.last().second << m;
    return paint(all, page, below);
}

Plate::Hidden Plate::hidden(const Words& words, double high) {
    Hidden                  out;
    QHash<char16_t, int>    codes;
    std::vector<char16_t>   letters;
    const auto code = [&](char16_t c) {
        auto it = codes.find(c);
        if (it == codes.end()) {
            it = codes.insert(c, int(letters.size()));
            letters.push_back(c);
        }
        return *it;
    };
    const auto num = [](double v) { return QByteArray::number(v, 'f', 3).toStdString(); };
    out.content = "BT\n3 Tr\n";
    int font = -1;
    double was = 0;
    for (const auto& w : words.words()) {
        const double size = w.box.height();
        if (w.text.isEmpty() || !(size > 0.1) || !(w.box.width() > 0.1))
            continue;
        // Each letter is half as wide as the font is high; stretched so that the word is as wide as it looks.
        const double stretch = w.box.width() / (double(w.text.size()) * 0.5 * size) * 100;
        out.content += num(stretch) + " Tz\n1 0 0 1 " + num(w.box.left()) + ' ' + num(high - w.box.bottom() + size * 0.2) + " Tm\n";
        std::string run;
        const auto  flush = [&] { if (!run.empty()) out.content += '<' + run + "> Tj\n"; run.clear(); };
        const auto  text  = w.space ? w.text + ' ' : w.text;
        for (const QChar c : text) {
            const int k = code(c.unicode());
            if (k / 256 != font || size != was) {
                flush();
                font = k / 256;
                was  = size;
                out.content += "/PrismT" + std::to_string(font) + ' ' + num(size) + " Tf\n";
            }
            run += QByteArray::number(k % 256, 16).rightJustified(2, '0').toStdString();
        }
        flush();
    }
    out.content += "ET\n";
    for (size_t f = 0; f * 256 < letters.size(); ++f) {
        const size_t n = std::min<size_t>(256, letters.size() - f * 256);
        std::string  map = "/CIDInit /ProcSet findresource begin\n12 dict begin\nbegincmap\n/CIDSystemInfo << /Registry (Adobe) /Ordering (UCS) /Supplement 0 >> def\n/CMapName /Adobe-Identity-UCS def\n/CMapType 2 def\n1 begincodespacerange\n<00> <FF>\nendcodespacerange\n";
        for (size_t i = 0; i < n; i += 100) {                  // a hundred to a block, as the standard has it
            const size_t to = std::min(n, i + 100);
            map += std::to_string(to - i) + " beginbfchar\n";
            for (size_t k = i; k < to; ++k)
                map += '<' + QByteArray::number(int(k), 16).rightJustified(2, '0').toStdString() + "> <" + QByteArray::number(int(letters[f * 256 + k]), 16).rightJustified(4, '0').toStdString() + ">\n";
            map += "endbfchar\n";
        }
        map += "endcmap\nCMapName currentdict /CMap defineresource pop\nend\nend\n";
        out.fonts.push_back({map, int(n)});
    }
    return out;
}
