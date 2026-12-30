#include "Glass.hpp"

#include <QSGMaterialShader>
#include <cmath>
#include <cstring>

namespace {
    struct Sliders : QSGMaterial {                             // laid out as in light.frag, from the opacity on
        float       numbers[24] = {};
        QSGTexture *picture = nullptr, *edges = nullptr;
        QSGMaterialType* type() const override { static QSGMaterialType one; return &one; }
        QSGMaterialShader* createShader(QSGRendererInterface::RenderMode) const override;
        int compare(const QSGMaterial* o) const override { return this == o ? 0 : this < o ? -1 : 1; } // each has numbers of its own
    };
    struct Shader : QSGMaterialShader {
        Shader() {
            setShaderFileName(VertexStage, ":/prism/shaders/light.vert.qsb");
            setShaderFileName(FragmentStage, ":/prism/shaders/light.frag.qsb");
        }
        bool updateUniformData(RenderState& state, QSGMaterial* now, QSGMaterial*) override {
            auto* to = state.uniformData()->data();
            if (state.isMatrixDirty()) memcpy(to, state.combinedMatrix().constData(), 64);
            const float o = state.opacity();
            memcpy(to + 64, &o, 4);
            memcpy(to + 80, static_cast<Sliders*>(now)->numbers, sizeof(Sliders::numbers));
            return true;
        }
        void updateSampledImage(RenderState& state, int binding, QSGTexture** texture, QSGMaterial* now, QSGMaterial*) override {
            auto* m = static_cast<Sliders*>(now);
            auto* t = binding == 2 && m->edges ? m->edges : m->picture;
            t->commitTextureOperations(state.rhi(), state.resourceUpdateBatch());
            *texture = t;
        }
    };
    QSGMaterialShader* Sliders::createShader(QSGRendererInterface::RenderMode) const { return new Shader; }
}

GlassNode::GlassNode() : m_geometry(QSGGeometry::defaultAttributes_TexturedPoint2D(), 4) {
    setGeometry(&m_geometry);
    setMaterial(new Sliders);
    setFlag(OwnsMaterial);
}
void GlassNode::set(const QRectF& rect, QSGTexture* picture, QSGTexture* edges, const Develop::Light& l, bool pixels) {
    QSGGeometry::updateTexturedRectGeometry(&m_geometry, rect, picture->normalizedTextureSubRect());
    auto*       m = static_cast<Sliders*>(material());
    const auto  g = Develop::glass(l);
    const auto& b = g.balance;
    const float all[24] = {b[0], b[1], b[2], 0, b[3], b[4], b[5], 0, b[6], b[7], b[8], 0,
                           float(std::pow(2, l.exposure)), float(l.black), float(1 / (l.white - l.black)), float(1 / l.middle), float(l.shadows), float(l.highlights), float(l.contrast), g.rich,
                           g.brown, g.sharp, edges && l.sharpness > 0 ? 1.f : 0.f, 0};
    memcpy(m->numbers, all, sizeof all);
    for (auto* t : {picture, edges})
        if (t) {
            t->setFiltering(pixels ? QSGTexture::Nearest : QSGTexture::Linear);
            t->setHorizontalWrapMode(QSGTexture::ClampToEdge);
            t->setVerticalWrapMode(QSGTexture::ClampToEdge);
        }
    m->picture = picture;
    m->edges   = edges;
    m->setFlag(QSGMaterial::Blending, picture->hasAlphaChannel());
    markDirty(DirtyGeometry | DirtyMaterial);
}
QImage GlassNode::edges(const QImage& image, double sigma) {
    const auto all = Develop::edges(image, sigma);
    QImage     out(image.size(), QImage::Format_RGB32);
    for (int y = 0; y < out.height(); ++y) {
        auto*        d = reinterpret_cast<QRgb*>(out.scanLine(y));
        const float* s = all.data() + qsizetype(y) * out.width();
        for (int x = 0; x < out.width(); ++x) { const int v = std::clamp(int(std::lround(s[x] * 2 * 255)) + 128, 0, 255); d[x] = qRgb(v, v, v); }
    }
    return out;
}
