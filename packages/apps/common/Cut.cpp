#include "Cut.hpp"

#include <QSGGeometryNode>
#include <QSGMaterial>

#include <algorithm>
#include <array>
#include <cstring>

namespace {
    class Shader : public QSGMaterialShader {
      public:
        Shader() {
            setShaderFileName(VertexStage, ":/dynos/cut.vert.qsb");
            setShaderFileName(FragmentStage, ":/dynos/cut.frag.qsb");
            setFlag(UpdatesGraphicsPipelineState);
        }
        bool updateUniformData(RenderState& state, QSGMaterial*, QSGMaterial*) override {
            if (!state.isMatrixDirty())
                return false;
            const QMatrix4x4 all = state.combinedMatrix();
            std::memcpy(state.uniformData()->data(), all.constData(), 64);
            return true;
        }
        // What is there already stays as far as this lets it: times (1 - alpha), and nothing is added.
        bool updateGraphicsPipelineState(RenderState&, GraphicsPipelineState* to, QSGMaterial*, QSGMaterial*) override {
            to->blendEnable = true;
            to->srcColor    = GraphicsPipelineState::Zero;
            to->dstColor    = GraphicsPipelineState::OneMinusSrcAlpha;
            to->separateBlendFactors = false;
            return true;
        }
    };

    class Material : public QSGMaterial {
      public:
        Material() { setFlag(Blending); }
        QSGMaterialType* type() const override {
            static QSGMaterialType only;
            return &only;
        }
        QSGMaterialShader* createShader(QSGRendererInterface::RenderMode) const override { return new Shader; }
        int                compare(const QSGMaterial*) const override { return 0; }
    };
}

Cut* Cut::of(QQuickItem* page) {
    for (auto* child : page->childItems())
        if (auto* known = qobject_cast<Cut*>(child))
            return known;
    return new Cut(page);
}

Cut::Cut(QQuickItem* page) : QQuickItem(page) {
    setFlag(ItemHasContents);
    setZ(1e6);
    const auto follow = [this, page] { setSize(page->size()); update(); };
    connect(page, &QQuickItem::widthChanged, this, follow);
    connect(page, &QQuickItem::heightChanged, this, follow);
    follow();
}

void Cut::setRadius(double radius) {
    if (radius == m_radius)
        return;
    m_radius = radius;
    update();
}

QSGNode* Cut::updatePaintNode(QSGNode* old, UpdatePaintNodeData*) {
    const float R = std::min({m_radius, width() / 2, height() / 2}), W = width(), H = height();
    if (R < 1) {
        delete old;
        return nullptr;
    }
    auto* node = static_cast<QSGGeometryNode*>(old);
    if (!node) {
        node           = new QSGGeometryNode;
        auto* geometry = new QSGGeometry(QSGGeometry::defaultAttributes_TexturedPoint2D(), 16, 24);
        geometry->setDrawingMode(QSGGeometry::DrawTriangles);
        for (int i = 0; i < 4; ++i)
            for (int k = 0; k < 6; ++k)
                geometry->indexDataAsUShort()[6 * i + k] = 4 * i + std::array{0, 1, 2, 2, 1, 3}[k];
        node->setGeometry(geometry);
        node->setMaterial(new Material);
        node->setFlags(QSGNode::OwnsGeometry | QSGNode::OwnsMaterial);
    }
    auto* v = node->geometry()->vertexDataAsTexturedPoint2D();
    for (int i = 0; i < 4; ++i) { // from the centre of the corner (0, 0) to where the corner would be if it were not round (1, 1)
        const bool  RIGHT = i & 1, LOW = i & 2;
        const float X = RIGHT ? W - R : R, Y = LOW ? H - R : R, TO_X = RIGHT ? W : 0, TO_Y = LOW ? H : 0;
        v[4 * i + 0].set(X, Y, 0, 0);
        v[4 * i + 1].set(TO_X, Y, 1, 0);
        v[4 * i + 2].set(X, TO_Y, 0, 1);
        v[4 * i + 3].set(TO_X, TO_Y, 1, 1);
    }
    node->markDirty(QSGNode::DirtyGeometry);
    return node;
}
