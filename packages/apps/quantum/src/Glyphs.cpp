#include "Glyphs.hpp"
#include "Boxes.hpp"

#include <QFontDatabase>
#include <QFontMetricsF>
#include <QGlyphRun>
#include <QPainter>
#include <QTextLayout>
#include <cmath>

QString Glyphs::family(const QString& wanted) {
    for (const QString& name : {wanted, QString("JetBrains Mono"), QString("JetBrainsMono Nerd Font")})
        if (!name.isEmpty() && QFontDatabase::hasFamily(name))
            return name;
    return QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
}

std::shared_ptr<Glyphs> Glyphs::of(const QString& family, qreal pixels, qreal spacing) {
    static QHash<QString, std::weak_ptr<Glyphs>> all;
    auto&                                        entry = all[family + QString(" %1 %2").arg(pixels).arg(spacing)];
    auto                                         it    = entry.lock();
    if (!it)
        entry = it = std::make_shared<Glyphs>(family, pixels, spacing);
    return it;
}

Glyphs::Glyphs(const QString& family, qreal pixels, qreal spacing) : m_font(family) {
    m_font.setPixelSize(std::max(4, qRound(pixels)));
    m_font.setFixedPitch(true);
    m_font.setHintingPreference(QFont::PreferNoHinting);
    m_font.setStyleStrategy(QFont::PreferAntialias);
    const QFontMetricsF m(m_font);
    const int           up = int(std::ceil(m.ascent())), tall = up + int(std::ceil(m.descent()));
    m_cell     = {std::max(2, qRound(m.horizontalAdvance('0'))), std::max(4, qRound(tall * spacing))};
    m_baseline = up + (m_cell.height() - tall) / 2;
    m_line     = std::max(1, qRound(m.lineWidth()));
    empty();
}

void Glyphs::empty() {
    m_masks.image   = QImage(WIDTH, m_cell.height() * 4, QImage::Format_Alpha8);
    m_colours.image = QImage(WIDTH, m_cell.height() * 2, QImage::Format_RGBA8888_Premultiplied);
    m_masks.image.fill(0);
    m_colours.image.fill(0);
    m_masks.count = m_colours.count = 1;                         // the first is empty
    m_known.clear();
    for (auto& kind : m_quick)
        std::fill(std::begin(kind), std::end(kind), Picture());
    ++m_round;
}

// Someone may look at every letter of Unicode one after another. A graphics card has no place for all of them.
void Glyphs::makeRoom() {
    if (m_masks.image.height() > 6000 || m_colours.image.height() > 3000)
        empty();
}

Glyphs::Picture Glyphs::of(char32_t rune, bool bold, bool italic, int cells) {
    if (rune <= ' ')
        return {};
    const int kind = bold + 2 * italic;
    if (rune < 128) {
        Picture& quick = m_quick[kind][rune];
        if (!quick.tile)
            quick = add(draw(rune, bold, italic, 1), 1);
        return quick;
    }
    const quint64 key = quint64(rune) << 4 | quint64(kind) << 2 | quint64(cells);
    if (const auto it = m_known.constFind(key); it != m_known.cend())
        return *it;
    return m_known[key] = add(draw(rune, bold, italic, cells), cells);
}

QImage Glyphs::draw(char32_t rune, bool bold, bool italic, int cells) const {
    QImage image(m_cell.width() * cells, m_cell.height(), QImage::Format_ARGB32_Premultiplied);
    image.fill(0);
    if (isBox(rune)) {
        drawBox(rune, image);
        return image;
    }
    QFont font = m_font;
    font.setBold(bold);
    font.setItalic(italic);
    QTextLayout layout(Rune::text(rune), font);
    layout.beginLayout();
    const QTextLine line = layout.createLine();
    layout.endLayout();
    const auto runs = layout.glyphRuns();
    if (!line.isValid() || runs.isEmpty())
        return image;

    // A letter of the font itself stands where the font wants it. One of another font has to fit into the cell.
    const qreal wide  = line.naturalTextWidth();
    qreal       scale = 1, down = m_baseline;
    if (runs[0].rawFont().familyName() != QRawFont::fromFont(font).familyName()) {
        QRectF ink;
        for (const QGlyphRun& run : runs)
            for (int i = 0; i < run.glyphIndexes().size(); ++i)
                ink |= run.rawFont().boundingRect(run.glyphIndexes()[i]).translated(run.positions()[i] - QPointF(0, line.ascent()));
        scale = std::min({1.0, image.width() / std::max({1.0, wide, ink.width()}), image.height() / std::max(1.0, ink.height())});
        down -= std::max(0.0, m_baseline + ink.bottom() * scale - image.height()) + std::min(0.0, m_baseline + ink.top() * scale);
    }
    QPainter p(&image);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    p.setPen(Qt::white);
    p.translate((image.width() - wide * scale) / 2, down);
    p.scale(scale, scale);
    for (const QGlyphRun& run : runs)
        p.drawGlyphRun({0, -line.ascent()}, run);
    return image;
}

Glyphs::Picture Glyphs::add(const QImage& picture, int cells) {
    // Letters come out white, so only the cover counts. What has colours of its own is something else.
    bool colour = false;
    for (int y = 0; y < picture.height() && !colour; ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(picture.constScanLine(y));
        for (int x = 0; x < picture.width() && !colour; ++x)
            colour = std::abs(qRed(line[x]) - qAlpha(line[x])) > 8 || std::abs(qBlue(line[x]) - qAlpha(line[x])) > 8;
    }
    Sheet&    sheet = colour ? m_colours : m_masks;
    const int w = m_cell.width(), h = m_cell.height();
    const Picture out{uint32_t(sheet.count), colour};
    for (int i = 0; i < cells; ++i, ++sheet.count) {
        const int x = sheet.count % perRow() * w, y = sheet.count / perRow() * h;
        if (y + h > sheet.image.height())
            sheet.image = sheet.image.copy(0, 0, WIDTH, sheet.image.height() * 2);
        const QImage part = picture.copy(i * w, 0, w, h).convertToFormat(sheet.image.format());
        for (int row = 0; row < h; ++row)
            memcpy(sheet.image.scanLine(y + row) + x * (colour ? 4 : 1), part.constScanLine(row), size_t(w) * (colour ? 4 : 1));
    }
    return out;
}
