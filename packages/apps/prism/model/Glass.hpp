// The picture on the screen with the sliders of light on it, drawn by the graphics card: moving one costs no more than drawing the window.
#pragma once
#include "core/Develop.hpp"

#include <QSGGeometryNode>
#include <QSGMaterial>
#include <QSGTexture>

class GlassNode : public QSGGeometryNode {
  public:
    GlassNode();
    void set(const QRectF& rect, QSGTexture* picture, QSGTexture* edges, const Develop::Light& light, bool pixels); // the textures stay with whoever gave them
    static QImage edges(const QImage& image, double sigma);    // for the second texture

  private:
    QSGGeometry m_geometry;
};
