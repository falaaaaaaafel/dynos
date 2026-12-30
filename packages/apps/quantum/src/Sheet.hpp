// A page of cells for the graphics card: three textures and one rectangle. The first texture says what is in each cell,
// and only the rows of it that changed are sent; the other two are the pictures of the letters.
#pragma once
#include "Glyphs.hpp"
#include <QColor>
#include <QSGGeometryNode>
#include <QSGMaterial>
#include <QSGTexture>
#include <vector>

class QQuickWindow;

// Four values for each cell, as sheet.frag reads them.
struct Ready {
    enum Mark : uint8_t { Colour = 1, Strike = 16, Overline = 32, Blink = 64 }; // and the kind of underline << 1
    uint8_t  tile[2] = {0, 0}, marks = 0, unused = 255;
    uint32_t text = 0, ground = 0, line = 0;                 // red, green, blue, alpha: in the order of the memory
};
uint32_t bytesOf(QRgb colour, int alpha = 255);

class Sheet {                                                // what the page shows; lives on the side of the window
  public:
    struct Cursor {
        QRectF  where;                                       // in pixels
        QPointF along{1, 0};
        qreal   stretch = 1, corner = 0;
        QColor  body, ink;
        bool    outline = false;
    };
    void     reset(QSize cells) { size = cells; ready.assign(size_t(cells.width() * cells.height()), {}); all(); }
    Ready*   row(int y) { return ready.data() + y * size.width(); }
    void     all() { dirty.assign(size_t(size.height()), 1); }

    static inline QString   shaders;                         // the folder they are in
    std::shared_ptr<Glyphs> glyphs;
    QSize                   size;                            // columns and rows
    std::vector<Ready>      ready;
    std::vector<char>       dirty;                           // rows
    Cursor                  cursor;
    int                     offset = 0;                      // pixels of the first row that are above the edge
    int                     height = 0;                      // pixels that are seen
    bool                    dark = false;                    // of blinking
};

class SheetNode : public QSGGeometryNode {
  public:
    SheetNode();
    void take(QQuickWindow* window, Sheet& sheet, QPointF at, qreal scale); // on its thread, while it stands still
};
