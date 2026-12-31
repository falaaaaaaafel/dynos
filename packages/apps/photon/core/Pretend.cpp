#include "Pretend.hpp"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QPainter>
#include <QPointer>
#include <algorithm>
#include <cmath>

namespace {
    // A film that the pretended ffmpeg cut without encoding lies in the boxes of an MP4.
    QByteArray bare(const QByteArray& all) { return all.startsWith('\0') ? all.mid(all.indexOf('{'), all.indexOf('}') - all.indexOf('{') + 1) : all; }

    class PretendCanvas : public Engine::Canvas {
      public:
        explicit PretendCanvas(Pretend* e) : m_engine(e) {}
        void paint(uint framebuffer, const QSize& size) override {
            auto* gl = QOpenGLContext::currentContext()->functions();
            // mpv wants OpenGL as it is at first (render_gl.h). Where blending is still on, its colours add up.
            for (const auto& [what, name] : {std::pair{GL_BLEND, "blending"}, {GL_DEPTH_TEST, "depth test"}, {GL_STENCIL_TEST, "stencil test"}, {GL_SCISSOR_TEST, "scissors"}, {GL_CULL_FACE, "culling"}})
                if (gl->glIsEnabled(GLenum(what)))
                    qWarning("mpv would draw wrong: OpenGL has %s on", name);
            GLint program = 0;
            gl->glGetIntegerv(GL_CURRENT_PROGRAM, &program);
            if (program)
                qWarning("mpv would draw wrong: OpenGL has a program");
            gl->glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
            if (Pretend::plain) {               // where only the interface is measured
                gl->glClearColor(0.55f, 0.6f, 0.7f, 1);
                gl->glClear(GL_COLOR_BUFFER_BIT);
                return;
            }
            GLint texture = 0;
            gl->glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &texture);
            const auto picture = paint(size).convertToFormat(QImage::Format_RGBA8888);
            gl->glBindTexture(GL_TEXTURE_2D, GLuint(texture));
            gl->glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            gl->glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, size.width(), size.height(), GL_RGBA, GL_UNSIGNED_BYTE, picture.constBits());
            gl->glBindTexture(GL_TEXTURE_2D, 0);
        }
        QImage paint(const QSize& size) override { return m_engine ? m_engine->draw(size) : QImage(size, QImage::Format_RGB32); }

      private:
        QPointer<Pretend> m_engine;
    };
    double number(const QVariant& v) {                         // mpv takes "no" where a number is missing
        bool         ok = false;
        const double d  = v.toDouble(&ok);
        return ok ? d : -1;
    }
}

Pretend::Pretend(QObject* parent) : Engine(parent) {
    for (const auto& [k, v] : std::initializer_list<std::pair<const char*, QVariant>>{{"pause", false}, {"speed", 1.}, {"volume", 100.}, {"mute", false}, {"aid", 1}, {"sid", false}, {"secondary-sid", false}, {"eof-reached", false}, {"loop-file", false}, {"ab-loop-a", "no"}, {"ab-loop-b", "no"}, {"idle-active", true}, {"hwdec-current", "vaapi"}, {"frame-drop-count", 0}, {"decoder-frame-drop-count", 0}, {"chapter", -1}})
        m_values[k] = v;
    m_timer.setInterval(20);
    connect(&m_timer, &QTimer::timeout, this, &Pretend::tick);
}

void Pretend::watch(const QStringList& names) {
    for (const auto& name : names)
        QMetaObject::invokeMethod(this, [this, name] { emit changed(name, m_values.value(name)); }, Qt::QueuedConnection);
}
void Pretend::say(const QString& name, const QVariant& value) {
    if (m_values.value(name) == value && m_values.contains(name))
        return;
    m_values[name] = value;
    emit changed(name, value);
}

void Pretend::set(const QString& name, const QVariant& value) {
    wanted[name] = value;
    if (name == "time-pos")
        return go(value.toDouble());
    if (name == "pause" && !value.toBool() && m_values["eof-reached"].toBool())
        say("eof-reached", m_at >= m_length - 0.001);
    if (name == "sid" || name == "aid" || name == "secondary-sid") {
        auto tracks = m_values["track-list"].toList();
        const auto kind = name == "aid" ? "audio" : "sub";
        for (auto& t : tracks) {
            auto m = t.toMap();
            if (m["type"] == kind && name != "secondary-sid")
                m["selected"] = m["id"] == value;
            t = m;
        }
        say("track-list", tracks);
    }
    say(name, value);
    if (name == "video-rotate" && m_loaded) {
        auto v = m_values["video-params"].toMap();
        v["rotate"] = value;
        say("video-params", v);
    }
    m_clock.restart();
    m_timer.isActive() || !m_loaded || m_values["pause"].toBool() ? void() : m_timer.start();
    emit redraw();
}

void Pretend::command(const QVariantList& words) {
    asked << words;
    const auto name = words.value(0).toString();
    if (name == "loadfile") {
        m_later = words;
        QMetaObject::invokeMethod(this, [this] {
            const auto later = std::exchange(m_later, {});
            if (later.isEmpty())
                return;
            const auto what = later.value(1).toString();
            if (what.startsWith("edl://") && later.value(4).toMap()["access-references"] != "yes") { // a list of pieces leads to other files
                m_loaded = false, m_timer.stop();
                emit ended("unrecognized file format");
                return;
            }
            load(what);
            if (const auto options = later.value(4).toMap(); m_loaded && options.contains("start"))
                go(options["start"].toDouble());
        }, Qt::QueuedConnection);
    } else if (name == "stop") {
        m_loaded = false, m_timer.stop();
        say("idle-active", true);
        emit ended("stop");
    } else if (!m_later.isEmpty() && name != "stop") {
        return;                                                // while a film is being opened mpv refuses all these
    } else if (name == "seek") {
        const double by = words.value(1).toDouble();
        const auto   how = words.value(2).toString();
        go(how.contains("absolute-percent") ? by / 100 * m_length : how.contains("absolute") ? by : m_at + by);
    } else if (name == "frame-step" || name == "frame-back-step") {
        set("pause", true);
        go(m_at + (name == "frame-step" ? 1 : -1) / m_rate);
    } else if (name == "sub-add" || name == "audio-add") {
        const auto type   = name.section('-', 0, 0);
        auto       tracks = m_values["track-list"].toList();
        int        id = 1;
        for (const auto& v : std::as_const(tracks)) {
            const auto t = v.toMap();
            id += t["type"] == type;
            if (words.value(2) == "cached" && t["external-filename"] == words.value(1))
                return set("sid", t["id"]);
        }
        auto at = tracks.begin();                              // in which order they come is not certain: here the last one is the first
        while (at != tracks.end() && !(at->toMap()["external"].toBool() && at->toMap()["type"] == type))
            ++at;
        tracks.insert(at, QVariantMap{{"id", id}, {"type", type}, {"external", true}, {"external-filename", words.value(1)}, {"title", words.value(1).toString().section('/', -1)}, {"selected", false}});
        say("track-list", tracks);
        if (words.value(2) != "auto")
            set(type == "sub" ? "sid" : "aid", id);
    }
}

void Pretend::load(const QString& what) {
    QVariantMap facts;
    double      length = 0;
    if (what.startsWith("edl://")) {                           // edl://!no_chapters;%N%path,start,length;…
        const auto bytes = what.toUtf8();
        for (qsizetype i = 6; i < bytes.size();) {
            if (bytes[i] == '%') {
                const auto end = bytes.indexOf('%', i + 1), size = bytes.mid(i + 1, end - i - 1).toLongLong();
                if (QFile f(QString::fromUtf8(bytes.mid(end + 1, size))); f.open(QIODevice::ReadOnly) && facts.isEmpty())
                    facts = QJsonDocument::fromJson(bare(f.readAll())).object().toVariantMap();
                i = end + 1 + size;
                auto stop = bytes.indexOf(';', i);
                if (stop < 0) stop = bytes.size();
                length += bytes.mid(i, stop - i).split(',').value(2).toDouble();
                i = stop + 1;
            } else {
                const auto stop = bytes.indexOf(';', i);
                i               = stop < 0 ? bytes.size() : stop + 1;
            }
        }
    } else {
        QFile f(what);
        if (!what.contains("://") && (!f.open(QIODevice::ReadOnly) || (facts = QJsonDocument::fromJson(bare(f.readAll())).object().toVariantMap()).isEmpty())) {
            m_loaded = false, m_timer.stop();
            say("idle-active", true);
            emit ended("unrecognized file format");
            return;
        }
        length = facts.value("length", 120).toDouble();
    }
    m_length = length, m_at = 0;
    m_rate   = facts.value("rate", 25).toDouble();
    m_wide   = facts.value("wide", 1920).toInt(), m_high = facts.value("high", 1080).toInt();
    m_loaded = true;
    auto tracks = facts.value("tracks").toList();
    if (tracks.isEmpty()) {
        if (m_wide > 0)
            tracks << QVariantMap{{"id", 1}, {"type", "video"}, {"codec", "h264"}, {"selected", true}, {"demux-w", m_wide}, {"demux-h", m_high}, {"demux-fps", m_rate}};
        tracks << QVariantMap{{"id", 1}, {"type", "audio"}, {"codec", "aac"}, {"selected", true}, {"demux-channel-count", 2}, {"demux-samplerate", 48000}};
    }
    say("idle-active", false);
    say("eof-reached", false);
    say("track-list", tracks);
    say("chapter-list", what.startsWith("edl://!no_chapters") ? QVariantList() : facts.value("chapters").toList());
    say("duration", m_length);
    m_values["time-pos"] = -1;
    say("time-pos", 0.);
    say("dwidth", m_wide > 0 ? QVariant(m_wide) : QVariant()), say("dheight", m_wide > 0 ? QVariant(m_high) : QVariant());
    say("container-fps", m_rate);
    say("video-params", m_wide > 0 ? QVariant(QVariantMap{{"pixelformat", "yuv420p"}, {"w", m_wide}, {"h", m_high}, {"colormatrix", "bt.709"}, {"primaries", facts.value("hdr").toBool() ? "bt.2020" : "bt.709"}, {"gamma", facts.value("hdr").toBool() ? "pq" : "bt.1886"}, {"colorlevels", "limited"}, {"rotate", wanted.value("video-rotate", 0)}, {"par", 1.}, {"max-luma", facts.value("hdr").toBool() ? 1000. : 203.}}) : QVariant());
    say("audio-params", QVariantMap{{"channel-count", 2}, {"samplerate", 48000}, {"hr-channels", "stereo"}});
    say("video-bitrate", 8.2e6), say("audio-bitrate", 192e3);
    say("metadata", facts.value("metadata").toMap());
    emit opened();
    m_clock.restart();
    if (!m_values["pause"].toBool())
        m_timer.start();
    emit redraw();
}

void Pretend::go(double to) {
    if (!m_loaded)
        return;
    m_at = std::clamp(to, 0., m_length);
    say("time-pos", m_at);
    const auto chapters = m_values["chapter-list"].toList();
    int        now = -1;
    for (int i = 0; i < chapters.size(); ++i)
        if (chapters[i].toMap()["time"].toDouble() <= m_at + 0.001)
            now = i;
    say("chapter", now);
    if (m_at >= m_length - 0.0005)
        say("pause", true), m_timer.stop();
    say("eof-reached", m_at >= m_length - 0.0005);
    m_clock.restart();
    emit redraw();
}
void Pretend::tick() { pass(double(m_clock.restart()) / 1000); }
void Pretend::pass(double seconds) {
    if (!m_loaded || m_values["pause"].toBool()) {
        m_timer.stop();
        return;
    }
    double       to = m_at + seconds * m_values["speed"].toDouble();
    const double a = number(m_values["ab-loop-a"]), b = number(m_values["ab-loop-b"]);
    if (wanted.value("play-direction") == "backward")
        to = std::max(0., m_at - seconds * m_values["speed"].toDouble());
    if (a >= 0 && b > a && m_at < b && to >= b)
        to = a;
    if (to >= m_length && (m_values["loop-file"] == "inf" || m_values["loop-file"] == true))
        to = 0;
    go(to);
}

QImage Pretend::draw(const QSize& size) const {
    QImage out(size.expandedTo({1, 1}), QImage::Format_RGB32);
    out.fill(Qt::black);
    if (!m_loaded || m_wide <= 0)
        return out;
    QPainter p(&out);
    p.setRenderHints(QPainter::SmoothPixmapTransform | QPainter::Antialiasing);
    const int    turn = wanted.value("video-rotate").toInt();
    const double w = turn % 180 ? m_high : m_wide, h = turn % 180 ? m_wide : m_high;
    const double scale = std::min(out.width() / w, out.height() / h);
    const QRectF where((out.width() - w * scale) / 2, (out.height() - h * scale) / 2, w * scale, h * scale);
    if (!scenery.isEmpty() && m_scenery.isNull())
        const_cast<Pretend*>(this)->m_scenery = QImage(scenery);
    p.setClipRect(where);
    p.translate(where.center());
    p.rotate(turn);
    const QRectF own(-m_wide * scale / 2, -m_high * scale / 2, m_wide * scale, m_high * scale);
    if (!m_scenery.isNull()) {                                 // the camera moves slowly over the picture
        const double part = 0.8, x = 0.1 + 0.1 * std::sin(m_at / 9), y = 0.1 + 0.05 * std::cos(m_at / 11);
        QRectF       from(m_scenery.width() * x, m_scenery.height() * y, m_scenery.width() * part, m_scenery.height() * part);
        const double shape = double(m_wide) / m_high;
        if (from.width() / from.height() > shape) { const double n = from.height() * shape; from.adjust((from.width() - n) / 2, 0, -(from.width() - n) / 2, 0); }
        else { const double n = from.width() / shape; from.adjust(0, (from.height() - n) / 2, 0, -(from.height() - n) / 2); }
        p.drawImage(own, m_scenery, from);
    } else {                                                   // bars of known colours, and a mark that shows the time
        static const QColor bars[] = {"#bfbfbf", "#bfbf00", "#00bfbf", "#00bf00", "#bf00bf", "#bf0000", "#0000bf"};
        for (int i = 0; i < 7; ++i)
            p.fillRect(QRectF(own.x() + own.width() * i / 7, own.y(), own.width() / 7 + 1, own.height()), bars[i]);
        p.fillRect(QRectF(own.x() + own.width() * (m_length > 0 ? m_at / m_length : 0) - 2, own.bottom() - own.height() / 8, 4, own.height() / 8), Qt::white);
    }
    return out;
}

std::shared_ptr<Engine::Canvas> Pretend::canvas(bool) {
    return std::make_shared<PretendCanvas>(this);
}
