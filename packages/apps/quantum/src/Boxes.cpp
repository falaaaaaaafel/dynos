#include "Boxes.hpp"

#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <array>

// U+2500 … U+257F as four arms: up, right, down, left. 1 light, 2 heavy, 3 double. Those that are no arms are 0.
static constexpr std::array<const char*, 128> ARMS = {
    "0101", "0202", "1010", "2020", "0000", "0000", "0000", "0000", "0000", "0000", "0000", "0000", "0110", "0210", "0120", "0220",
    "0011", "0012", "0021", "0022", "1100", "1200", "2100", "2200", "1001", "1002", "2001", "2002", "1110", "1210", "2110", "1120",
    "2120", "2210", "1220", "2220", "1011", "1012", "2011", "1021", "2021", "2012", "1022", "2022", "0111", "0112", "0211", "0212",
    "0121", "0122", "0221", "0222", "1101", "1102", "1201", "1202", "2101", "2102", "2201", "2202", "1111", "1112", "1211", "1212",
    "2111", "1121", "2121", "2112", "2211", "1122", "1221", "2212", "1222", "2122", "2221", "2222", "0000", "0000", "0000", "0000",
    "0303", "3030", "0310", "0130", "0330", "0013", "0031", "0033", "1300", "3100", "3300", "1003", "3001", "3003", "1310", "3130",
    "3330", "1013", "3031", "3033", "0313", "0131", "0333", "1303", "3101", "3303", "1313", "3131", "3333", "0000", "0000", "0000",
    "0000", "0000", "0000", "0000", "0001", "1000", "0100", "0010", "0002", "2000", "0200", "0020", "0201", "1020", "0102", "2010"};

bool isBox(char32_t r) {
    return (r >= 0x2500 && r < 0x25a0) || (r >= 0x2800 && r < 0x2900) || (r >= 0x1fb00 && r < 0x1fb3c) || (r >= 0xe0b0 && r < 0xe0b8);
}

namespace {
struct Pen {
    QPainter p;
    int      w, h, t;            // t: thickness of a light line
    explicit Pen(QImage& cell) : p(&cell), w(cell.width()), h(cell.height()), t(std::max(1, qRound(cell.height() * 0.055))) {}
    void box(int x, int y, int width, int height) { p.fillRect(x, y, width, height, Qt::white); }
    void carve(int x, int y, int width, int height) {
        p.setCompositionMode(QPainter::CompositionMode_Clear);
        box(x, y, width, height);
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    }
    void smooth(qreal width) {
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(Qt::white, width, Qt::SolidLine, Qt::FlatCap));
        p.setBrush(Qt::NoBrush);
    }
};
}

static void arms(Pen& d, const char* arm) {
    const int  t = d.t, x = (d.w - t) / 2, y = (d.h - t) / 2; // where a light line begins
    const auto half  = [&](char a) { return a == '3' ? 3 * t : a == '2' ? 2 * t : a == '1' ? t : 0; };
    const auto start = [&](int middle, int thick) { return middle - (thick - t) / 2; };
    const char up = arm[0], right = arm[1], down = arm[2], left = arm[3];
    const int  tall = std::max(half(left), half(right)), wide = std::max(half(up), half(down)); // what they have to reach across
    const int  top = tall ? start(y, tall) : y, low = tall ? top + tall : y + t, west = wide ? start(x, wide) : x, east = wide ? west + wide : x + t;
    if (up != '0') d.box(start(x, half(up)), 0, half(up), low);
    if (down != '0') d.box(start(x, half(down)), top, half(down), d.h - top);
    if (left != '0') d.box(0, start(y, half(left)), east, half(left));
    if (right != '0') d.box(west, start(y, half(right)), d.w - west, half(right));
    // A double line is a thick one with a groove. Where two of them meet the grooves meet; a single line stops them.
    const bool acrossV = up == '3' && down == '3', acrossH = left == '3' && right == '3';
    const int  inV = tall == 3 * t ? 0 : t, inH = wide == 3 * t ? 0 : t;
    if (up == '3') d.carve(x, 0, t, acrossV ? d.h : y + t - inV);
    if (down == '3') d.carve(x, y + inV, t, d.h - y - inV);
    if (left == '3') d.carve(0, y, acrossH ? d.w : x + t - inH, t);
    if (right == '3') d.carve(x + inH, y, d.w - x - inH, t);
    if (acrossV && left == '1' && right == '1') d.box(0, y, d.w, t);
    if (acrossH && up == '1' && down == '1') d.box(x, 0, t, d.h);
}

static void dashes(Pen& d, int count, bool heavy, bool upright) {
    const int thick = heavy ? 2 * d.t : d.t, length = upright ? d.h : d.w, across = ((upright ? d.w : d.h) - d.t) / 2 - (thick - d.t) / 2;
    const int gap = std::max(1, qRound(length * 0.3 / count));
    for (int i = 0; i < count; ++i) {
        const int from = length * i / count + gap / 2, to = length * (i + 1) / count - (gap - gap / 2);
        upright ? d.box(across, from, thick, to - from) : d.box(from, across, to - from, thick);
    }
}

static void arc(Pen& d, bool toRight, bool toBottom) {
    const qreal  x = (d.w - d.t) / 2 + d.t / 2.0, y = (d.h - d.t) / 2 + d.t / 2.0, r = std::min(d.w, d.h) / 2.0 - 1.5; // straight where it meets its neighbour
    const qreal  sx = toRight ? 1 : -1, sy = toBottom ? 1 : -1, round = 0.5522847498 * r; // a quarter circle as a Bézier curve
    QPainterPath path({x, toBottom ? qreal(d.h) : 0.0});
    path.lineTo(x, y + sy * r);
    path.cubicTo({x, y + sy * (r - round)}, {x + sx * (r - round), y}, {x + sx * r, y});
    path.lineTo(toRight ? d.w : 0, y);
    d.smooth(d.t);
    d.p.drawPath(path);
}

static void block(Pen& d, int n) {     // U+2580 + n
    const auto high = [&](int eighths) { return qRound(d.h * eighths / 8.0); };
    const auto wide = [&](int eighths) { return qRound(d.w * eighths / 8.0); };
    if (n == 0) d.box(0, 0, d.w, high(4));
    else if (n <= 8) d.box(0, d.h - high(n), d.w, high(n));
    else if (n <= 15) d.box(0, 0, wide(16 - n), d.h);
    else if (n == 16) d.box(wide(4), 0, d.w - wide(4), d.h);
    else if (n <= 19) d.p.fillRect(0, 0, d.w, d.h, QColor(255, 255, 255, 64 * (n - 16)));
    else if (n == 20) d.box(0, 0, d.w, high(1));
    else if (n == 21) d.box(d.w - wide(1), 0, wide(1), d.h);
    else {                             // quarters: 1 above left, 2 above right, 4 below left, 8 below right
        static constexpr int parts[] = {4, 8, 1, 13, 9, 7, 11, 2, 6, 14};
        for (int i = 0; i < 4; ++i)
            if (parts[n - 22] & 1 << i)
                d.box(i % 2 ? wide(4) : 0, i / 2 ? high(4) : 0, i % 2 ? d.w - wide(4) : wide(4), i / 2 ? d.h - high(4) : high(4));
    }
}

static void braille(Pen& d, int bits) {
    static constexpr int column[] = {0, 0, 0, 1, 1, 1, 0, 1}, row[] = {0, 1, 2, 0, 1, 2, 3, 3};
    const qreal          r = std::min(d.w / 4.0, d.h / 8.0) * 0.72;
    d.smooth(0);
    d.p.setPen(Qt::NoPen);
    d.p.setBrush(Qt::white);
    for (int i = 0; i < 8; ++i)
        if (bits & 1 << i)
            d.p.drawEllipse(QPointF(d.w * (0.25 + 0.5 * column[i]), d.h * (0.125 + 0.25 * row[i])), r, r);
}

static void sixths(Pen& d, int n) {    // the two that would be half blocks are left out in Unicode
    const int bits = n + 1 + (n + 1 >= 21) + (n + 2 >= 42);
    const int x[] = {0, (d.w + 1) / 2, d.w}, y[] = {0, qRound(d.h / 3.0), qRound(d.h * 2 / 3.0), d.h};
    for (int i = 0; i < 6; ++i)
        if (bits & 1 << i)
            d.box(x[i % 2], y[i / 2], x[i % 2 + 1] - x[i % 2], y[i / 2 + 1] - y[i / 2]);
}

static void arrow(Pen& d, int n) {     // the separators of a status line: triangles, then half circles
    const bool   toLeft = n & 2, thin = n & 1;
    const qreal  w = d.w, h = d.h, from = toLeft ? w : 0, to = toLeft ? 0 : w;
    QPainterPath path({from, 0});
    if (n < 4)
        path.lineTo(to, h / 2);
    else
        path.cubicTo({from + (to - from) * 1.33, 0}, {from + (to - from) * 1.33, h}, {from, h});
    path.lineTo(from, h);
    d.smooth(d.t);
    thin ? d.p.drawPath(path) : d.p.fillPath(path, Qt::white);
}

void drawBox(char32_t rune, QImage& cell) {
    Pen d(cell);
    if (rune >= 0x1fb00) return sixths(d, int(rune - 0x1fb00));
    if (rune >= 0xe0b0) return arrow(d, int(rune - 0xe0b0));
    if (rune >= 0x2800) return braille(d, int(rune - 0x2800));
    if (rune >= 0x2580) return block(d, int(rune - 0x2580));
    const int n = int(rune - 0x2500);
    if (n >= 4 && n < 12) return dashes(d, n < 8 ? 3 : 4, n % 2, n / 2 % 2);
    if (n >= 0x4c && n < 0x50) return dashes(d, 2, n % 2, n / 2 % 2);
    if (n >= 0x6d && n <= 0x70) return arc(d, n == 0x6d || n == 0x70, n <= 0x6e);
    if (n >= 0x71 && n <= 0x73) {
        d.smooth(d.t);
        if (n != 0x72) d.p.drawLine(QLineF(d.w + 0.5, -0.5 * d.h / d.w, -0.5, d.h + 0.5 * d.h / d.w));
        if (n != 0x71) d.p.drawLine(QLineF(-0.5, -0.5 * d.h / d.w, d.w + 0.5, d.h + 0.5 * d.h / d.w));
        return;
    }
    arms(d, ARMS[n]);
}
