// Small items that show what was measured or drawn: the scopes, the camera, the past of a recording, a title.
#pragma once
#include "Loudness.hpp"
#include "Recorder.hpp"
#include <QColor>
#include <QPointer>
#include <QQuickPaintedItem>

class Scope : public QQuickPaintedItem {                       // of the light in a picture, see Light.hpp
    Q_OBJECT
    Q_PROPERTY(QString kind MEMBER m_kind WRITE setKind NOTIFY kindChanged) // histogram, waveform, parade, vectors
    Q_PROPERTY(QColor line MEMBER m_line NOTIFY kindChanged)
  public:
    using QQuickPaintedItem::QQuickPaintedItem;
    void             paint(QPainter* p) override;
    void             setKind(const QString& k) { m_kind = k, update(), emit kindChanged(); }
    Q_INVOKABLE void feed(const QImage& picture) { m_picture = picture, update(); }

  signals:
    void kindChanged();

  private:
    QString m_kind = "histogram";
    QColor  m_line = Qt::gray;
    QImage  m_picture;
};

class CameraView : public QQuickItem {                         // what the camera sees
    Q_OBJECT
    Q_PROPERTY(Recorder* recorder MEMBER m_recorder WRITE setRecorder NOTIFY changed)
    Q_PROPERTY(bool mirrored MEMBER m_mirrored NOTIFY changed) // as in a mirror, whatever the film shows
    Q_PROPERTY(bool round MEMBER m_round NOTIFY changed)       // a disc; a ring around it makes its edge smooth
  public:
    explicit CameraView(QQuickItem* parent = nullptr);
    void setRecorder(Recorder* r);

  signals:
    void changed();

  protected:
    QSGNode* updatePaintNode(QSGNode* old, UpdatePaintNodeData*) override;

  private:
    QPointer<Recorder> m_recorder;
    bool               m_mirrored = true, m_round = false, m_new = true;
};

class PastLevels : public QQuickPaintedItem {                  // the loudness of a recording so far; the newest at the right
    Q_OBJECT
    Q_PROPERTY(Recorder* recorder MEMBER m_recorder WRITE setRecorder NOTIFY changed)
    Q_PROPERTY(QColor colour MEMBER m_colour NOTIFY changed)
  public:
    using QQuickPaintedItem::QQuickPaintedItem;
    void paint(QPainter* p) override;
    void setRecorder(Recorder* r);

  signals:
    void changed();

  private:
    QPointer<Recorder> m_recorder;
    QColor             m_colour = Qt::red;
};

class TitleView : public QQuickPaintedItem {                   // exactly as it will be in the film
    Q_OBJECT
    Q_PROPERTY(QVariantMap title MEMBER m_title WRITE setTitle NOTIFY changed)
  public:
    using QQuickPaintedItem::QQuickPaintedItem;
    void paint(QPainter* p) override;
    void setTitle(const QVariantMap& t) { m_title = t, update(), emit changed(); }

  signals:
    void changed();

  private:
    QVariantMap m_title;
};
