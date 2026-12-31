#include "Leaf.hpp"

#include <QFile>
#include "core/Draw.hpp"

#include <QFontMetricsF>
#include <cmath>

QByteArray Source::bytes() const {
    {
        const QMutexLocker held(&m_lock);
        if (!m_bytes.isEmpty())
            return m_bytes;
    }
    if (pdf)
        return pdf->bytes();
    if (path.isEmpty())
        throw Trouble("The image no longer exists.");
    return Safe::read(path, 2LL << 30);
}
QByteArray Source::head() const {
    {
        const QMutexLocker held(&m_lock);
        if (!m_bytes.isEmpty()) return m_bytes.left(1 << 19);
    }
    QFile f(path);
    return !path.isEmpty() && f.open(QIODevice::ReadOnly) ? f.read(1 << 19) : QByteArray();
}
void Source::hold(const QByteArray& b) {
    const QMutexLocker held(&m_lock);
    m_bytes = b;
}

QTransform Leaf::shown() const {
    const QRectF c = crop.isEmpty() ? QRectF(QPointF(), size) : crop;
    const auto   t = QTransform::fromTranslate(-c.x(), -c.y());
    switch (((turn % 4) + 4) % 4) {
        case 1: return t * QTransform(0, 1, -1, 0, c.height(), 0);
        case 2: return t * QTransform(-1, 0, 0, -1, c.width(), c.height());
        case 3: return t * QTransform(0, -1, 1, 0, 0, c.width());
        default: return t;
    }
}

QList<Mark> Prints::on(const QSizeF& page, int index, int count) const {
    QList<Mark> all;
    if (!water.isEmpty()) {
        Mark m;
        m.kind    = Mark::Text;
        m.text    = water;
        m.font    = font;
        m.bold    = true;
        m.align   = 1;
        m.line    = colour;
        m.opacity = strength;
        m.turn    = turn;
        m.size    = 100;
        // Across the page at its angle: as wide as three quarters of the line through the middle.
        const auto   s = Draw::wordSize(m, 0);
        const double a = std::abs(turn) * M_PI / 180, line = std::min(page.width() / std::max(1e-3, std::cos(a)), page.height() / std::max(1e-3, std::sin(a)));
        m.size = waterSize > 0 ? waterSize : std::min(line * 0.75 / s.width() * 100, std::min(page.width(), page.height()) * 0.4);
        const auto   is = Draw::wordSize(m, 0);
        const double g  = 2 * Draw::room(m);
        m.box = QRectF(QPointF(page.width() / 2 - (is.width() + g) / 2, page.height() / 2 - (is.height() + g) / 2), QSizeF(is.width() + g + 1, is.height() + g));
        all << m;
    }
    if (numbers && index >= skip) {
        Mark m;
        m.kind = Mark::Text;
        m.text = QString(form).replace("%1", QString::number(first + index - skip)).replace("%2", QString::number(first + count - skip - 1));
        m.font = font;
        m.size = size;
        m.line = QColor("#1d1d1f");
        const bool even  = (first + index - skip) % 2 == 0, outer = place.endsWith("outer");
        m.align = place.endsWith("left") ? 0 : place.endsWith("right") ? 2 : outer ? (even ? 0 : 2) : 1;
        const double high = size * 1.25 + 2 * Draw::room(m), edge = 28;
        m.box = QRectF(36, place.startsWith("top") ? edge - high / 2 : page.height() - edge - high / 2, page.width() - 72, high);
        all << m;
    }
    return all;
}
