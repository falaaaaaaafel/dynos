// The loudness of a whole file over its time, measured on its samples (Sound.hpp), and the curve that shows it. What was
// measured once is kept, in a file that says nothing about its name.
#pragma once
#include "Sound.hpp"
#include "Tool.hpp"
#include <QColor>
#include <QQuickPaintedItem>

class Loudness : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString path MEMBER m_path WRITE setPath NOTIFY pathChanged) // empty: nothing is measured
    Q_PROPERTY(double progress READ progress NOTIFY changed)   // 0 … 1
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(double integrated READ integrated NOTIFY changed) // LUFS
    Q_PROPERTY(double truePeak READ truePeak NOTIFY changed)   // dBTP
    Q_PROPERTY(bool keep MEMBER m_keep NOTIFY pathChanged)     // false in private mode
  public:
    explicit Loudness(QObject* parent = nullptr);
    void                setPath(const QString& path);
    double              progress() const { return m_curve.empty() ? m_progress : 1; }
    bool                ready() const { return !m_curve.empty(); }
    double              integrated() const { return m_curve.loudness; }
    double              truePeak() const { return m_curve.loudest; }
    const Sound::Curve& curve() const { return m_curve; }
    Q_INVOKABLE QVariantMap level(double at) const;            // {rms, peak} there

  signals:
    void pathChanged();
    void changed();
    void measured();

  private:
    void                          begin();
    void                          measure();
    QString                       file() const;
    QString                       m_path;
    Sound::Curve                  m_curve, m_making;
    std::unique_ptr<Sound::Meter> m_meter;
    Tool                          m_tool, m_facts;
    QByteArray                    m_rest;
    double                        m_progress = 0, m_length = 0, m_said = 0;
    bool                          m_keep = true;
};

class LoudnessCurve : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(Loudness* loudness MEMBER m_loudness WRITE setLoudness NOTIFY changed)
    Q_PROPERTY(QVariantMap film MEMBER m_film WRITE setFilm NOTIFY changed) // the edited film whose sound is shown; empty: the file
    Q_PROPERTY(QColor colour MEMBER m_colour WRITE setColour NOTIFY changed)
    Q_PROPERTY(bool mirrored MEMBER m_mirrored NOTIFY changed) // up and down from the middle, or up from the ground
    Q_PROPERTY(double from MEMBER m_from WRITE setFrom NOTIFY changed) // the seconds at both ends; 0, 0: all
    Q_PROPERTY(double to MEMBER m_to WRITE setTo NOTIFY changed)
  public:
    explicit LoudnessCurve(QQuickItem* parent = nullptr);
    void paint(QPainter* p) override;
    void setLoudness(Loudness* l);
    void setFilm(const QVariantMap& f) { m_film = f, update(), emit changed(); }
    void setColour(const QColor& c) { m_colour = c, update(), emit changed(); }
    void setFrom(double v) { m_from = v, update(), emit changed(); }
    void setTo(double v) { m_to = v, update(), emit changed(); }

  signals:
    void changed();

  private:
    Loudness*   m_loudness = nullptr;
    QVariantMap m_film;
    QColor      m_colour = Qt::white;
    bool        m_mirrored = false;
    double      m_from = 0, m_to = 0;
};
