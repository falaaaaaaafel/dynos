#include "Sheet.hpp"

#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QQuickWindow>
#include <QSGMaterialShader>
#include <cstring>
#ifndef GL_R8
#define GL_R8 0x8229
#endif

uint32_t bytesOf(QRgb c, int alpha) {
    const uint8_t b[] = {uint8_t(qRed(c)), uint8_t(qGreen(c)), uint8_t(qBlue(c)), uint8_t(alpha)};
    uint32_t      out;
    memcpy(&out, b, 4);
    return out;
}

namespace {
// A texture that is filled piece by piece. Made with OpenGL itself: the way Qt has for it (QRhi) is private, and a
// program that uses it no longer starts after the next update of Qt.
class Board {
  public:
    explicit Board(bool letters) : m_letters(letters) {}
    ~Board() { forget(); }

    void resize(QQuickWindow* window, QSize size) {
        forget();
        m_size   = size;
        auto* gl = QOpenGLContext::currentContext()->functions();
        gl->glGenTextures(1, &m_id);
        gl->glBindTexture(GL_TEXTURE_2D, m_id);
        for (const auto& [what, value] : {std::pair{GL_TEXTURE_MIN_FILTER, GL_NEAREST}, {GL_TEXTURE_MAG_FILTER, GL_NEAREST}, {GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE}, {GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE}})
            gl->glTexParameteri(GL_TEXTURE_2D, GLenum(what), value);
        gl->glTexImage2D(GL_TEXTURE_2D, 0, m_letters ? GL_R8 : GL_RGBA8, size.width(), size.height(), 0, m_letters ? GL_RED : GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        gl->glBindTexture(GL_TEXTURE_2D, 0);
        m_texture.reset(QNativeInterface::QSGOpenGLTexture::fromNative(m_id, window, size, QQuickWindow::TextureHasAlphaChannel));
        m_texture->setFiltering(QSGTexture::Nearest);
    }
    void put(QRect where, const uchar* data) {               // rows without a gap between them
        auto* gl = QOpenGLContext::currentContext()->functions();
        gl->glBindTexture(GL_TEXTURE_2D, m_id);
        gl->glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        gl->glTexSubImage2D(GL_TEXTURE_2D, 0, where.x(), where.y(), where.width(), where.height(), m_letters ? GL_RED : GL_RGBA, GL_UNSIGNED_BYTE, data);
        gl->glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        gl->glBindTexture(GL_TEXTURE_2D, 0);
    }
    QSize       size() const { return m_size; }
    QSGTexture* texture() const { return m_texture.get(); }

  private:
    void forget() {
        if (m_id && QOpenGLContext::currentContext())
            QOpenGLContext::currentContext()->functions()->glDeleteTextures(1, &m_id);
        m_id = 0;
    }
    bool                        m_letters;
    GLuint                      m_id = 0;
    QSize                       m_size;
    std::unique_ptr<QSGTexture> m_texture;
};

struct Numbers {                                             // the same as in sheet.glsl
    float matrix[16], cursor[4], pull[4], body[4], ink[4], cell[4], grid[4], opacity;
};

class Material : public QSGMaterial {
  public:
    Material() { setFlag(Blending); }
    QSGMaterialType*   type() const override { static QSGMaterialType it; return &it; }
    QSGMaterialShader* createShader(QSGRendererInterface::RenderMode) const override;
    int                compare(const QSGMaterial* o) const override { return this < o ? -1 : this > o; } // each page is one of its own

    Board   cells{false}, masks{true}, colours{false};
    Numbers numbers{};
    std::shared_ptr<Glyphs> glyphs;
    int     round = 0;
    int     sent[2] = {0, 0};                                // pictures in the sheets that are there already
};

class Shader : public QSGMaterialShader {
  public:
    Shader() {
        setShaderFileName(VertexStage, Sheet::shaders + "/sheet.vert.qsb");
        setShaderFileName(FragmentStage, Sheet::shaders + "/sheet.frag.qsb");
    }
    bool updateUniformData(RenderState& state, QSGMaterial* now, QSGMaterial*) override {
        Numbers& n = static_cast<Material*>(now)->numbers;
        memcpy(n.matrix, state.combinedMatrix().constData(), sizeof n.matrix);
        n.opacity = state.opacity();
        memcpy(state.uniformData()->data(), &n, sizeof n);
        return true;
    }
    void updateSampledImage(RenderState& state, int binding, QSGTexture** texture, QSGMaterial* now, QSGMaterial*) override {
        const auto* m = static_cast<Material*>(now);
        *texture      = (binding == 1 ? m->cells : binding == 2 ? m->masks : m->colours).texture();
        (*texture)->commitTextureOperations(state.rhi(), state.resourceUpdateBatch());
    }
};
QSGMaterialShader* Material::createShader(QSGRendererInterface::RenderMode) const { return new Shader; }

// New pictures since the last time, a row of the sheet at a time.
void send(QQuickWindow* window, Board& board, int& sent, const Glyphs& glyphs, bool colour) {
    const QImage& sheet = glyphs.sheet(colour);
    const int     bytes = colour ? 4 : 1, h = glyphs.cell().height(), w = glyphs.cell().width();
    if (board.size() != sheet.size()) {
        board.resize(window, sheet.size());
        sent = 0;
    }
    for (const int count = glyphs.tiles(colour); sent < count;) {
        const int row = sent / glyphs.perRow(), from = sent % glyphs.perRow(), to = std::min(count - row * glyphs.perRow(), glyphs.perRow());
        QByteArray data;
        for (int y = row * h; y < (row + 1) * h; ++y)
            data.append(reinterpret_cast<const char*>(sheet.constScanLine(y)) + from * w * bytes, (to - from) * w * bytes);
        board.put({from * w, row * h, (to - from) * w, h}, reinterpret_cast<const uchar*>(data.constData()));
        sent += to - from;
    }
}

void put(float* out, std::initializer_list<qreal> values) {
    for (const qreal v : values)
        *out++ = float(v);
}
}

SheetNode::SheetNode() {
    setGeometry(new QSGGeometry(QSGGeometry::defaultAttributes_TexturedPoint2D(), 4));
    setMaterial(new Material);
    setFlags(OwnsGeometry | OwnsMaterial);
}

void SheetNode::take(QQuickWindow* window, Sheet& s, QPointF at, qreal scale) {
    auto*        m    = static_cast<Material*>(material());
    const Glyphs& g    = *s.glyphs;
    const QSize  cell = g.cell(), seen(cell.width() * s.size.width(), s.height);
    QSGGeometry::updateTexturedRectGeometry(geometry(), {at, QSizeF(seen) / scale}, {QPointF(0, s.offset), QSizeF(seen)});

    if (m->glyphs != s.glyphs || m->round != g.round()) {    // another font: all pictures anew
        m->glyphs = s.glyphs;
        m->round  = g.round();
        m->sent[0] = m->sent[1] = 0;
    }
    send(window, m->masks, m->sent[0], g, false);
    send(window, m->colours, m->sent[1], g, true);
    if (const QSize size(s.size.width() * 4, s.size.height()); m->cells.size() != size) {
        m->cells.resize(window, size);
        s.all();
    }
    for (int y = 0; y < s.size.height(); ++y) {
        const int from = y;
        while (y < s.size.height() && std::exchange(s.dirty[y], 0))
            ++y;
        if (y > from)
            m->cells.put({0, from, s.size.width() * 4, y - from}, reinterpret_cast<const uchar*>(s.row(from)));
    }

    const Sheet::Cursor& c = s.cursor;
    Numbers&             n = m->numbers;
    put(n.cursor, {c.where.center().x(), c.where.center().y(), c.where.width() / 2, c.where.height() / 2});
    put(n.pull, {c.along.x(), c.along.y(), c.stretch, c.corner});
    put(n.body, {c.body.redF(), c.body.greenF(), c.body.blueF(), c.where.isEmpty() ? 0 : c.body.alphaF()});
    put(n.ink, {c.ink.redF(), c.ink.greenF(), c.ink.blueF(), c.outline ? 1.0 : 0.0});
    put(n.cell, {qreal(cell.width()), qreal(cell.height()), std::min(g.baseline() + g.line(), cell.height() - 2 * g.line()) + g.line() / 2.0, qreal(g.line())});
    put(n.grid, {qreal(s.size.width()), qreal(s.size.height()), qreal(g.perRow()), s.dark ? 1.0 : 0.0});
    markDirty(DirtyGeometry | DirtyMaterial);
}
