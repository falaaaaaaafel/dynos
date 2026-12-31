#include "Recorder.hpp"
#include "Places.hpp"
#include "Bake.hpp"
#include "Desktop.hpp"
#include "Media.hpp"
#include "Queue.hpp"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QStorageInfo>
#include <cmath>
#include <cstring>

namespace {
    constexpr double ROOM = 300e6;                             // bytes that stay free on the disk
    const QString    MARK = ".photon-recording-";
}

QString Recorder::script() { return qEnvironmentVariable("PHOTON_WINDOW_RECORDER", "/usr/share/dynos/dynoshell/scripts/record-window.sh"); }
bool    Recorder::windowRecorder() const { return QFileInfo(script()).isReadable() && !Tool::path("gpu-screen-recorder").isEmpty(); }
QString Recorder::place(const QString& kind) {
    const auto where = Places::of(kind == "sound" ? QStandardPaths::MusicLocation : QStandardPaths::MoviesLocation);
    return where.isEmpty() ? QDir::homePath() : where;
}

Recorder::Recorder(Queue* queue, Desktop* desktop, QObject* parent) : QObject(parent), m_queue(queue), m_desktop(desktop) {
    m_shot = {{"kind", "film"}, {"camera", ""}, {"microphone", ""}, {"system", false}, {"what", "screen"}, {"pointer", true}, {"mirror", false}, {"countdown", 3}, {"high", 720}, {"lossless", false}, {"hardware", false}};
    connect(&m_tool, &Tool::data, this, &Recorder::feel);
    connect(&m_tool, &Tool::line, this, [this](const QByteArray& line) {
        bool         peak = false;
        const double v    = Take::level(line, &peak);
        if (v > -999)
            peak ? level(m_rms, v, 0) : level(v, m_peak, 0.05);
    });
    connect(&m_tool, &Tool::done, this, &Recorder::over);
    m_tick.setInterval(250);
    connect(&m_tick, &QTimer::timeout, this, [this] {
        m_bytes = 0;
        for (const auto& p : std::as_const(m_parts))
            m_bytes += double(QFileInfo(p).size());
        emit ticked();
        if (const QStorageInfo disk(m_folder); m_state == "recording" && disk.isValid() && double(disk.bytesAvailable()) < ROOM) {
            m_trouble = "The disk is almost full. The recording has been ended; all of it is kept.";
            finish();
        }
    });
    m_countdown.setInterval(1000);
    connect(&m_countdown, &QTimer::timeout, this, [this] {
        if (--m_count > 0)
            return emit counted();
        m_countdown.stop();
        emit counted();
        if (kind() == "screen")                                // the others have counted too, on the clock of the camera
            begin(0);
        else {
            m_since.start();
            go("recording");
        }
    });
}
Recorder::~Recorder() {
    mixers(false);
    if (m_asked)
        m_desktop->stopKey(false);
}

void Recorder::go(const QString& state) {
    m_wanted = false;
    if (state == m_state)
        return;
    m_state = state;
    state == "recording" ? m_tick.start() : m_tick.stop();
    // From the whole screen no window of ours should be needed to end it.
    const bool ask = kind() == "screen" && (state == "recording" || state == "paused" || state == "counting");
    if (ask != m_asked && m_desktop)
        m_desktop->stopKey(m_asked = ask);
    emit stateChanged();
}
double Recorder::seconds() const { return m_before + (m_state == "recording" && m_since.isValid() ? double(m_since.elapsed()) / 1000 : 0); }

// ---- before ----------------------------------------------------------------------------------------------------------------

void Recorder::findCameras() {
    m_cameras.clear();
    bool there = false;
    for (const auto& c : Take::cameras(qEnvironmentVariable("PHOTON_CAMERAS", "/sys/class/video4linux"))) {
        m_cameras << QVariantMap{{"id", c.id}, {"name", c.name}};
        there |= c.id == m_shot["camera"].toString();
    }
    if (!there && !m_cameras.isEmpty())                        // the one of last time, if it is still there
        m_shot["camera"] = m_cameras.first().toMap()["id"];
}
void Recorder::peek() {
    findCameras();
    m_shot["kind"] = "film", m_shot["microphone"] = QString(), m_shot["system"] = false;
    m_trouble.clear();
    go("ready");
    emit shotChanged();
    emit devicesChanged();
    look();
}
void Recorder::prepare(const QString& kind) {
    if (m_state == "recording" || m_state == "paused" || m_state == "counting" || m_state == "finishing")
        return;
    m_shot["kind"] = kind;
    m_trouble.clear();
    m_before = m_bytes = 0;
    m_past.clear();
    m_clipped = false;
    findCameras();
    if (kind != "sound" && m_queue)
        m_queue->check();
    if (kind == "screen" && m_desktop)
        m_desktop->look();
    go("ready");
    emit shotChanged();
    emit devicesChanged();
    auto* tool = new Tool(this);
    connect(tool, &Tool::done, this, [this, tool](const QString&) {
        m_microphones.clear();
        bool there = m_shot["microphone"].toString().isEmpty();
        for (const auto& d : Take::sounds(tool->said())) {
            m_microphones << QVariantMap{{"id", d.id}, {"name", d.name}};
            there |= d.id == m_shot["microphone"].toString();
        }
        tool->deleteLater();
        if (!there || (this->kind() != "screen" && m_shot["microphone"].toString().isEmpty() && !m_shot["system"].toBool()))
            m_shot["microphone"] = m_microphones.isEmpty() ? QString() : m_microphones.first().toMap()["id"].toString();
        emit devicesChanged();
        emit shotChanged();
        if (m_state == "ready")
            look();
    });
    tool->start(Take::askSounds());
}
void Recorder::set(const QString& name, const QVariant& value) {
    if (m_shot.value(name) == value)
        return;
    m_shot[name] = value;
    if (m_state == "ready" && !m_trouble.isEmpty())            // it was about what has just been changed
        m_trouble.clear(), emit stateChanged();
    emit shotChanged();
    if (m_state == "ready" && QStringList{"camera", "microphone", "system", "mirror", "high"}.contains(name))
        look();
}
void Recorder::choose(const QString& what) {
    if (const auto no = Tool::missing({"slurp"}); !no.isEmpty()) {
        m_trouble = no;
        return emit stateChanged();
    }
    Call call{"slurp", {"-d", "-f", "%x %y %w %h %o"}, {}, false, true};
    if (what == "window") {
        call.arguments = {"-r", "-f", "%l"};
        for (const auto& v : m_desktop->windows()) {
            const auto w = v.toMap();
            call.input += QStringLiteral("%1,%2 %3x%4 %5\n").arg(w["x"].toInt()).arg(w["y"].toInt()).arg(w["wide"].toInt()).arg(w["high"].toInt()).arg(w["address"].toString()).toUtf8();
        }
        if (call.input.isEmpty()) {
            m_trouble = "There is no window to record.";
            return emit stateChanged();
        }
    }
    auto* tool = new Tool(this);
    connect(tool, &Tool::done, this, [this, tool, what](const QString& trouble) {
        const auto said = QString::fromUtf8(tool->said()).trimmed();
        tool->deleteLater();
        const auto n = said.split(' ');
        if (!trouble.isEmpty() || said.isEmpty())              // Escape: it stays as it was
            return;
        if (what == "window")
            m_shot["address"] = said;
        else if (n.size() >= 5 && n[2].toInt() > 15 && n[3].toInt() > 15)
            m_shot["region"] = QRect(n[0].toInt(), n[1].toInt(), n[2].toInt(), n[3].toInt()), m_shot["output"] = n[4];
        else
            return;
        m_shot["what"] = what;
        emit shotChanged();
    });
    tool->start(call);
}

void Recorder::look() {
    if (m_wanted)                                              // a late answer about the devices: the recording goes first
        return;
    m_picture = {};
    if (m_tool.running()) {                                    // first the camera must be free
        m_next = "look";
        return m_tool.stop();
    }
    const auto shot = Take::Shot::fromMap(m_shot);
    if (shot.kind == "film" && shot.camera.isEmpty()) {
        m_trouble = "No camera is connected.";
        return emit stateChanged();
    }
    if (shot.kind == "film")
        launch(Take::camera(shot, {}));
    else if (!shot.microphone.isEmpty() || shot.system)
        launch(Take::sound(shot, {}));
    else
        level(-120, -120, 0);
    m_writes = false;
}
void Recorder::launch(const Call& call) {
    m_frame.clear(), m_rest.clear();
    m_shows = kind() == "film";
    m_tool.start(call);
}

// ---- while -----------------------------------------------------------------------------------------------------------------

void Recorder::start() {
    if (m_state != "ready" || m_wanted)
        return;
    m_trouble.clear();
    const auto shot = Take::Shot::fromMap(m_shot);
    QString    no = Tool::missing({"ffmpeg"});
    if (no.isEmpty() && shot.kind == "screen")
        no = !Take::needsWindowRecorder(shot) ? Tool::missing({"wf-recorder"}) : windowRecorder() ? QString() : "Windows, and films without the pointer, need gpu-screen-recorder.";
    if (no.isEmpty() && shot.kind == "film" && shot.camera.isEmpty())
        no = "No camera is connected.";
    if (no.isEmpty() && shot.kind == "sound" && shot.microphone.isEmpty() && !shot.system)
        no = "Choose a microphone, or the sound of the computer.";
    if (no.isEmpty() && shot.what == "window" && shot.kind == "screen" && shot.address.isEmpty())
        no = "Choose a window first.";
    if (no.isEmpty() && shot.what == "region" && shot.kind == "screen" && shot.region.isEmpty())
        no = "Choose a part of the screen first.";
    const auto where = place(shot.kind);
    QDir().mkpath(where);
    m_folder = where + '/' + MARK + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss");
    if (no.isEmpty() && double(QStorageInfo(where).bytesAvailable()) < 2 * ROOM)
        no = "The disk is almost full: there is no room for a recording.";
    if (no.isEmpty() && !QDir().mkpath(m_folder))
        no = "Nothing may be written in the folder for recordings.";
    if (!no.isEmpty()) {
        m_folder.clear();
        m_trouble = no;
        return emit stateChanged();
    }
    m_name  = QStringLiteral("%1 %2").arg(shot.kind == "sound" ? "Audio Recording" : shot.kind == "film" ? "Film Recording" : "Screen Recording", QDateTime::currentDateTime().toString("yyyy-MM-dd 'at' HH.mm.ss"));
    m_parts.clear(), m_past.clear();
    m_before = m_bytes = 0;
    m_clipped = false;
    m_count   = std::clamp(m_shot["countdown"].toInt(), 0, 10);
    emit counted();
    if (m_count > 0)
        go("counting");
    m_wanted = true;
    if (shot.kind == "screen") {
        if (m_tool.running())                                  // nothing of ours listens while it is recorded
            m_next = "none", m_tool.stop();
        const auto then = [this] { m_count > 0 ? m_countdown.start() : begin(0); };
        return Take::mixing(shot).isEmpty() ? then() : mixers(true, then);
    }
    begin(m_count);
}

void Recorder::begin(double wait) {
    if (m_tool.running()) {
        m_next = QStringLiteral("begin %1").arg(wait);
        return m_writes ? void() : m_tool.stop();              // the file before this one is just being closed
    }
    auto shot     = Take::Shot::fromMap(m_shot);
    shot.hardware = m_card = !m_soft && m_queue && m_queue->hardware().contains("h264");
    shot.frugal   = shot.hardware && m_queue->frugal();
    m_parts << QStringLiteral("%1/%2.mkv").arg(m_folder).arg(m_parts.size() + 1, 3, 10, QChar(u'0'));
    m_writes = m_begins = true;
    m_since.invalidate();
    launch(shot.kind == "film" ? Take::camera(shot, m_parts.last(), wait) : shot.kind == "sound" ? Take::sound(shot, m_parts.last(), wait) : Take::screen(shot, m_parts.last(), Take::sourceOf(shot), script()));
    if (shot.kind == "screen") {
        m_begins = false;
        m_since.start();
        go("recording");
    }                                                          // the others begin with their first picture, or their first sound: see feel()
}

void Recorder::feel(const QByteArray& more) {
    if (std::exchange(m_begins, false)) {
        if (m_count > 0)
            m_countdown.start();
        else
            m_since.start(), go("recording");
    }
    if (m_shows) {
        m_frame += more;
        const auto size = qsizetype(Take::SEEN.width()) * Take::SEEN.height() * 4;
        if (m_frame.size() < size)
            return;
        const auto from  = (m_frame.size() / size - 1) * size;  // only the newest one is worth showing
        const bool first = m_picture.isNull();
        m_picture        = QImage(reinterpret_cast<const uchar*>(m_frame.constData() + from), Take::SEEN.width(), Take::SEEN.height(), QImage::Format_RGB32).copy();
        m_frame.remove(0, from + size);
        emit pictured();
        if (first)
            emit stateChanged();
        return;
    }
    m_rest += more;
    constexpr qsizetype STEP = 2400, BYTES = STEP * 2 * sizeof(float); // 50 ms
    qsizetype           at = 0;
    for (; m_rest.size() - at >= BYTES; at += BYTES) {
        double sum = 0, top = 0;
        for (qsizetype i = 0; i < STEP * 2; ++i) {
            float v = 0;
            std::memcpy(&v, m_rest.constData() + at + i * qsizetype(sizeof(float)), sizeof(float));
            sum += double(v) * v, top = std::max(top, double(std::abs(v)));
        }
        level(10 * std::log10(std::max(sum / double(STEP * 2), 1e-12)), 20 * std::log10(std::max(top, 1e-6)), 0.05);
    }
    m_rest.remove(0, at);
}
void Recorder::level(double rms, double peak, double seconds) {
    m_rms = std::clamp(rms, -120., 0.), m_peak = std::clamp(peak, -120., 0.);
    const auto now = QDateTime::currentMSecsSinceEpoch();
    if (m_peak >= m_hold || now - m_held > 2000)
        m_hold = m_peak, m_held = now;
    m_clipped |= m_peak > -0.02 && m_state == "recording";
    if (seconds > 0 && m_state == "recording")
        m_past << float(m_rms);
    emit heard();
}

void Recorder::pause(bool on) {
    if (on && m_state == "recording") {
        m_before = seconds();
        m_since.invalidate();
        go("paused");
        m_next = kind() == "screen" ? QStringLiteral("none") : QStringLiteral("look");
        m_tool.finish(4000);
    } else if (!on && m_state == "paused") {
        m_count = 0;
        begin(0);
    }
}
void Recorder::finish() {
    if (m_state == "counting")
        return giveUp();
    if (m_state != "recording" && m_state != "paused")
        return;
    const bool writes = m_state == "recording" && m_tool.running();
    m_before = seconds();
    m_since.invalidate();
    go("finishing");
    if (writes)
        m_next = "wrap", m_tool.finish(kind() == "screen" ? 6000 : 4000);
    else if (m_tool.running()) {
        m_next = "wrap";
        if (!m_writes)
            m_tool.stop();
    } else
        wrap();
}
void Recorder::giveUp() {
    m_countdown.stop();
    m_count = 0;
    if (m_tool.running())
        m_next = "giveUp", m_tool.stop();
    else
        m_next = "giveUp", over({});
}
void Recorder::close() {
    if (m_state != "ready" && !m_state.isEmpty())
        return;
    m_next = "close";
    m_tool.running() ? m_tool.stop() : over({});
}

void Recorder::over(const QString& trouble) {
    const auto next   = std::exchange(m_next, {});
    const bool writes = std::exchange(m_writes, false);
    m_begins = false;
    if (next == "look" && m_state != "finishing")
        return look();
    if (next.startsWith("begin"))
        return begin(next.section(' ', 1).toDouble());
    if (next == "wrap")
        return wrap();
    if (next == "none")
        return;
    if (next == "close" || next == "giveUp") {
        mixers(false);
        m_picture = {};
        if (!m_folder.isEmpty())                               // it had not begun, or nobody wants it
            QDir(m_folder).removeRecursively();
        m_folder.clear(), m_parts.clear();
        m_before = m_bytes = 0;
        go(next == "close" ? QString() : QStringLiteral("ready"));
        if (next == "giveUp")
            look();
        return;
    }
    // Nobody asked it to end. If the graphics processor failed at once, the processor takes its place and nothing is lost.
    if (writes && m_card && !m_parts.isEmpty() && (!m_since.isValid() || m_since.elapsed() < 4000)) {
        m_soft = true;
        QFile::remove(m_parts.takeLast());
        if (m_state == "counting")
            m_countdown.stop(), m_count = 0;
        return begin(0);
    }
    m_countdown.stop();
    m_trouble = kind() == "film" && !writes ? "The camera gives no picture. Another program may be using it." : trouble.isEmpty() ? QStringLiteral("The recording has ended by itself.") : trouble;
    m_picture = {};
    if (writes && m_state == "recording") {                    // what is there is kept
        m_before = seconds();
        go("finishing");
        return wrap();
    }
    if (writes)
        QDir(m_folder).removeRecursively(), m_parts.clear(), go("ready");
    emit stateChanged();
}

// ---- after -----------------------------------------------------------------------------------------------------------------

void Recorder::wrap() {
    mixers(false);
    QStringList parts;
    for (const auto& p : std::as_const(m_parts))
        if (QFileInfo(p).size() > 0)
            parts << p;
    if (parts.isEmpty()) {
        if (m_trouble.isEmpty())
            m_trouble = "Nothing was recorded.";
        QDir(m_folder).removeRecursively();
    } else
        join(m_folder, parts, kind(), m_name);
    m_folder.clear(), m_parts.clear();
    m_picture = {};
    go({});
}
void Recorder::join(const QString& folder, const QStringList& parts, const QString& kind, const QString& name) {
    auto shot    = Take::Shot::fromMap(m_shot);
    shot.kind    = kind;
    const auto to = Take::ending(shot), target = Media::freeName(place(kind), name, to);
    auto       plan = Bake::join(parts, to, kind != "sound");
    for (const auto& p : parts)
        plan.bytes += double(QFileInfo(p).size());
    m_queue->put(plan, target, name, {}, [this, folder, target](const QString& trouble) {
        if (trouble.isEmpty())
            QDir(folder).removeRecursively();
        else
            findLeftovers();                                   // it can be tried again
        emit saved(target, trouble);
    });
    emit finished(target);
}
void Recorder::findLeftovers() {
    m_leftovers.clear();
    for (const auto* kind : {"film", "sound"})
        for (const auto& d : QDir(place(kind)).entryInfoList({MARK + '*'}, QDir::Dirs | QDir::Hidden)) {
            double size = 0;
            for (const auto& f : QDir(d.filePath()).entryInfoList({"*.mkv"}, QDir::Files))
                size += double(f.size());
            if (d.filePath() == m_folder)
                continue;
            if (size > 0)
                m_leftovers << QVariantMap{{"folder", d.filePath()}, {"when", QDateTime::fromString(d.fileName().mid(MARK.size()), "yyyyMMdd-HHmmss")}, {"size", Media::size(size)}, {"kind", kind}};
            else
                QDir(d.filePath()).removeRecursively();
        }
    emit leftoversChanged();
}
void Recorder::rescue(const QString& folder) {
    for (const auto& v : std::as_const(m_leftovers))
        if (const auto l = v.toMap(); l["folder"] == folder) {
            QStringList parts;
            for (const auto& f : QDir(folder).entryInfoList({"*.mkv"}, QDir::Files, QDir::Name))
                if (f.size() > 0)
                    parts << f.filePath();
            join(folder, parts, l["kind"].toString(), QStringLiteral("Recovered Recording %1").arg(l["when"].toDateTime().toString("yyyy-MM-dd 'at' HH.mm.ss")));
            m_leftovers.removeOne(v);
            return emit leftoversChanged();
        }
}
void Recorder::discard(const QString& folder) {
    if (QFileInfo(folder).fileName().startsWith(MARK))
        QDir(folder).removeRecursively();
    findLeftovers();
}

// The microphone and the sound of the computer, together in one source that a recorder can take.
void Recorder::mixers(bool on, std::function<void()> then) {
    if (!on) {
        for (const auto& id : std::exchange(m_modules, {}))
            QProcess::startDetached("pactl", {"unload-module", id});
        return;
    }
    auto wanted = std::make_shared<QStringList>(Take::mixing(Take::Shot::fromMap(m_shot)));
    auto step   = std::make_shared<std::function<void()>>();
    *step       = [this, wanted, then, step] {
        if (wanted->isEmpty() || !m_wanted) {                  // all are there, or it was given up meanwhile
            const auto go = then;
            QMetaObject::invokeMethod(this, [step] { *step = nullptr; }, Qt::QueuedConnection);
            return m_wanted ? go() : mixers(false);
        }
        auto* tool = new Tool(this);
        connect(tool, &Tool::done, this, [this, tool, step](const QString& trouble) {
            if (const auto id = QString::fromUtf8(tool->said()).trimmed(); trouble.isEmpty() && !id.isEmpty())
                m_modules.prepend(id);                         // the last one goes first
            tool->deleteLater();
            (*step)();
        });
        tool->start({"pactl", QStringList{"load-module"} + wanted->takeFirst().split(' '), {}, false, true});
    };
    (*step)();
}
