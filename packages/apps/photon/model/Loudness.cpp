#include "Loudness.hpp"
#include "Places.hpp"
#include "Facts.hpp"
#include "Film.hpp"
#include "Media.hpp"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QSaveFile>
#include <QStandardPaths>
#include <cmath>

Loudness::Loudness(QObject* parent) : QObject(parent) {
    connect(&m_tool, &Tool::data, this, [this](const QByteArray& more) {
        if (!m_meter)
            return;
        m_rest += more;
        const auto frames = m_rest.size() / qsizetype(2 * sizeof(float));
        std::vector<float> samples(size_t(frames) * 2);
        std::memcpy(samples.data(), m_rest.constData(), samples.size() * sizeof(float));
        m_rest.remove(0, frames * qsizetype(2 * sizeof(float)));
        m_meter->feed(samples.data(), frames);
        m_progress = m_length > 0 ? std::min(1., m_making.length() / m_length) : 0;
        if (m_progress - m_said > 0.02)
            m_said = m_progress, emit changed();
    });
    connect(&m_tool, &Tool::done, this, [this](const QString&) {
        if (!m_meter)
            return;
        m_meter->finish();
        m_making.loudness = m_meter->loudness(), m_making.loudest = m_meter->loudest();
        m_meter.reset();
        if (m_tool.stopped() || m_making.empty())
            return;
        m_curve = std::move(m_making);
        if (m_keep && QDir().mkpath(QFileInfo(file()).path()))
            if (QSaveFile f(file()); f.open(QIODevice::WriteOnly))
                f.write(m_curve.packed()), f.commit();
        emit changed();
        emit measured();
    });
    connect(&m_facts, &Tool::done, this, [this](const QString&) {
        if (const auto f = Facts::parse(m_path, m_facts.said()); f.first("audio") && !m_path.isEmpty())
            m_length = f.length, measure();
    });
}
QString Loudness::file() const {
    const QFileInfo info(m_path);
    const auto      name = QCryptographicHash::hash((info.canonicalFilePath() + '\n' + QString::number(info.size()) + '\n' + QString::number(info.lastModified().toMSecsSinceEpoch())).toUtf8(), QCryptographicHash::Sha256).toHex().left(32);
    return Places::of(QStandardPaths::GenericCacheLocation) + "/dynos/photon/" + QString::fromLatin1(name) + ".loud";
}
void Loudness::setPath(const QString& path) {
    if (path == m_path)
        return;
    m_meter.reset();
    m_tool.stop(), m_facts.stop();
    m_path  = path;
    m_curve = {};
    m_progress = m_said = 0;
    emit pathChanged();
    emit changed();
    if (path.isEmpty() || Media::isAddress(path) || !QFileInfo(path).isFile())
        return;
    if (QFile f(file()); f.open(QIODevice::ReadOnly))
        m_curve = Sound::Curve::unpacked(f.readAll());
    if (!m_curve.empty()) {
        emit changed();
        emit measured();
    } else
        begin();
}
void Loudness::begin() {
    if (m_tool.running() || m_facts.running())                 // it still hears that it shall stop
        QTimer::singleShot(50, this, [this, path = m_path] { if (path == m_path && m_curve.empty()) begin(); });
    else
        m_facts.start(Facts::call(m_path));
}
void Loudness::measure() {
    m_making = {};
    m_rest.clear();
    m_meter = std::make_unique<Sound::Meter>(2, m_making.step, [this](const Sound::Level& l) { m_making.rms.append(char(Sound::byteOf(l.rms))), m_making.peak.append(char(Sound::byteOf(l.truePeak))); });
    m_tool.start({"ffmpeg", QStringList{"-nostdin", "-v", "error"} + Input::of(m_path) + QStringList{"-map", "0:a:0", "-ac", "2", "-ar", QString::number(Sound::RATE), "-f", "f32le", "pipe:1"}, {}, true});
}
QVariantMap Loudness::level(double at) const {
    const auto l = m_curve.between(at, at + 0.1);
    return {{"rms", l.rms}, {"peak", l.peak}};
}

LoudnessCurve::LoudnessCurve(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    connect(this, &LoudnessCurve::changed, this, [this] { update(); });
}
void LoudnessCurve::setLoudness(Loudness* l) {
    if (m_loudness)
        m_loudness->disconnect(this);
    m_loudness = l;
    if (l)
        connect(l, &Loudness::measured, this, [this] { update(); });
    update();
    emit changed();
}

// One point per pixel. The filled part is the RMS, the faint one behind it the true peak; both in decibels from −54 to 0,
// so that the same distance is always the same factor.
void LoudnessCurve::paint(QPainter* p) {
    if (!m_loudness || !m_loudness->ready() || width() < 2)
        return;
    const auto&  curve = m_loudness->curve();
    const auto   film  = Film::fromMap(m_film);
    const bool   cut   = !film.pieces.isEmpty();
    const double all = cut ? film.length() : curve.length(), from = m_from, to = m_to > m_from ? m_to : all;
    const int    n = int(width());
    const double step = (to - from) / n, floor = -54;
    std::vector<Sound::Level> levels(static_cast<size_t>(n));
    for (int x = 0; x < n; ++x) {
        const double t = from + x * step;
        if (!cut)
            levels[size_t(x)] = curve.between(t, t + step);
        else if (const auto at = film.at(t); at.piece >= 0) {
            const auto& piece = film.pieces[at.piece];
            if (piece.source == m_loudness->property("path").toString() && piece.volume > 0 && !film.silent) {
                auto         l    = curve.between(at.source, at.source + step * piece.speed);
                const double gain = Sound::decibels(piece.volume);
                levels[size_t(x)] = {l.rms + gain, l.peak + gain, l.truePeak + gain};
            }
        }
    }
    const auto area = [&](bool peak) {
        const double base = m_mirrored ? height() / 2 : height(), high = m_mirrored ? height() / 2 - 0.5 : height() - 0.5;
        QPainterPath path;
        path.moveTo(0, base);
        for (int x = 0; x < n; ++x)
            path.lineTo(x + 0.5, base - high * Sound::share(peak ? levels[size_t(x)].truePeak : levels[size_t(x)].rms, floor));
        path.lineTo(n, base);
        if (m_mirrored)
            for (int x = n - 1; x >= 0; --x)
                path.lineTo(x + 0.5, base + high * Sound::share(peak ? levels[size_t(x)].truePeak : levels[size_t(x)].rms, floor));
        path.closeSubpath();
        return path;
    };
    auto faint = m_colour;
    faint.setAlphaF(faint.alphaF() * 0.4F);
    p->fillPath(area(true), faint);
    p->fillPath(area(false), m_colour);
}
