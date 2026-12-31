#include "Player.hpp"
#include "Bake.hpp"
#include "Cutter.hpp"
#include "Media.hpp"
#include "Memory.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QUrl>
#include <algorithm>
#include <cmath>
#include <numeric>

namespace {
    const QVariantMap SOUND{{"preset", "flat"}, {"bands", QVariantList{0., 0., 0., 0., 0., 0., 0., 0., 0., 0.}}, {"night", false}, {"mix", ""}, {"even", false}, {"level", 0.}, {"delay", 0.}};
    const QVariantMap PICTURE{{"brightness", 0.}, {"contrast", 0.}, {"saturation", 0.}, {"gamma", 0.}, {"hue", 0.}, {"sharp", 0.}, {"deinterlace", "auto"}, {"aspect", ""}, {"scaling", "fast"}, {"tone", "auto"}, {"smooth", false}, {"fill", false}, {"bars", QVariantList{}}};
    const QVariantMap LETTERING{{"size", 1.}, {"place", 1.}, {"colour", "#ffffff"}, {"back", "shadow"}, {"delay", 0.}, {"delay2", 0.}, {"shown", true}, {"own", false}};
    const QStringList WATCHED{"pause", "time-pos", "duration", "eof-reached", "paused-for-cache", "track-list", "chapter-list", "video-params", "audio-params", "container-fps", "metadata", "file-format", "file-size", "hwdec-current", "frame-drop-count", "decoder-frame-drop-count"};

    QString tongue(const QString& code) {                      // "eng" → English
        const auto l = QLocale(code);
        return code.isEmpty() || code == "und" ? QString() : l.language() == QLocale::C ? code : QLocale::languageToString(l.language());
    }
    QString codec(const QString& c) {
        static const QHash<QString, QString> names{{"h264", "H.264"}, {"hevc", "HEVC"}, {"av1", "AV1"}, {"vp9", "VP9"}, {"vp8", "VP8"}, {"mpeg2video", "MPEG-2"}, {"mpeg4", "MPEG-4"}, {"prores", "ProRes"}, {"mjpeg", "Motion JPEG"}, {"aac", "AAC"}, {"mp3", "MP3"}, {"flac", "FLAC"}, {"opus", "Opus"}, {"vorbis", "Vorbis"}, {"ac3", "Dolby Digital"}, {"eac3", "Dolby Digital Plus"}, {"truehd", "Dolby TrueHD"}, {"dts", "DTS"}, {"alac", "Apple Lossless"},
            {"subrip", "SubRip"}, {"ass", "ASS"}, {"mov_text", "Timed Text"}, {"webvtt", "WebVTT"}, {"hdmv_pgs_subtitle", "PGS"}, {"dvd_subtitle", "VobSub"}};
        return names.value(c, c.startsWith("pcm") ? QStringLiteral("PCM") : c.toUpper());
    }
    QString channels(int n) { return n == 1 ? QStringLiteral("Mono") : n == 2 ? QStringLiteral("Stereo") : n == 6 ? QStringLiteral("5.1") : n == 8 ? QStringLiteral("7.1") : n > 0 ? QStringLiteral("%1 channels").arg(n) : QString(); }
    QString signedText(double v, int digits) { return (v > 0 ? "+" : v < 0 ? "−" : "") + QString::number(std::abs(v), 'f', digits); }
}

Player::Player(Memory* memory, QObject* parent) : QObject(parent), m_memory(memory), m_engine(Engine::maker(this)), m_cutter(new Cutter(this)), m_sound(SOUND), m_picture(PICTURE), m_lettering(LETTERING) {
    connect(m_engine, &Engine::changed, this, &Player::heard);
    connect(this, &Player::atChanged, this, &Player::nameChapter);
    connect(m_engine, &Engine::ended, this, &Player::over);
    connect(m_engine, &Engine::opened, this, [this] {
        const bool fresh = std::exchange(m_loading, false);    // or the same one, edited
        m_open = true, m_trouble.clear();
        for (const auto* name : {"duration", "track-list", "chapter-list", "video-params", "audio-params", "container-fps", "metadata", "time-pos"})
            heard(name, m_engine->get(name));                  // what is as in the file before is not said again
        QMetaObject::invokeMethod(this, [this] {               // it may be over already, and the next one's turn
            if (m_open && !m_loading && !m_again)
                heard("eof-reached", m_engine->get("eof-reached"));
        }, Qt::QueuedConnection);
        applyGain();
        m_again = false;
        for (const auto& w : std::exchange(m_later, {}))
            addWords(w);
        if (!fresh) {                                          // all that lies beside the film is new to the engine
            if (!m_ownSound.isEmpty())
                m_engine->command({"audio-add", m_ownSound, "select"});
            for (const auto& w : std::as_const(m_wordFiles))
                putWords(w, w == m_wordFile);
        }
        if (m_late >= 0)                                       // after the engine has gone to where the film was
            QMetaObject::invokeMethod(this, [this] { if (m_late >= 0) go(m_late, !m_scrubbing); }, Qt::QueuedConnection);
        emit fileChanged();
        emit playingChanged();
        // The file may have become shorter since it was left: then it begins at its beginning.
        if (fresh && m_resumed > 0 && m_length > 0 && Memory::resumeAt(m_resumed, m_length) <= 0) {
            m_resumed = 0;                                     // the engine goes to that place first: ours comes after it
            QMetaObject::invokeMethod(this, [this, path = m_path] {
                if (path != m_path)
                    return;
                go(0);
                if (m_playNext)
                    play(true);
            }, Qt::QueuedConnection);
        }
        if (fresh)
            emit opened();
    });
    connect(m_cutter, &Cutter::changed, this, &Player::reload);
    m_told.setSingleShot(true);
    m_told.setInterval(500);
    connect(&m_told, &QTimer::timeout, this, &Player::factsChanged);
    m_scrub.setSingleShot(true);
    connect(&m_scrub, &QTimer::timeout, this, [this] { if (m_goal >= 0) m_engine->command({"seek", engineTime(m_goal), "absolute+keyframes"}); });
    m_engine->watch(WATCHED);
    for (const auto& name : PICTURE.keys())
        applyPicture(name);
    for (const auto& name : LETTERING.keys())
        applyLettering(name);
}
Player::~Player() { remember(); }

// ---- what is open ----------------------------------------------------------------------------------------------------------

QString Player::title() const {
    if (m_path.isEmpty())
        return {};
    if (m_index >= 0 && !m_list[m_index].title.isEmpty())
        return m_list[m_index].title;
    const auto named = m_meta.value("title").toString().trimmed(); // a song knows its name, a film is called like its file
    return !m_film && !named.isEmpty() ? named : Media::name(m_path);
}
bool Player::remote() const { return Media::isAddress(m_path); }

QVariantList Player::list() const {
    QVariantList all;
    for (const auto& e : m_list)
        all << QVariantMap{{"path", e.path}, {"title", e.title.isEmpty() ? Media::name(e.path) : e.title}, {"length", e.length}, {"remote", e.remote()}, {"sound", Media::isSound(e.path)}};
    return all;
}

QStringList Player::known(const QStringList& what, QStringList* words) {
    QStringList all;
    for (auto w : what) {
        if (w.startsWith("file:", Qt::CaseInsensitive))
            w = QUrl(w).toLocalFile();
        if (w.isEmpty())
            continue;
        if (Media::isAddress(w))
            all << w;
        else if (QFileInfo(w).isDir())
            all += Media::in(w);
        else if (Media::isWords(w) && words)
            *words << w;
        else
            all << QDir::cleanPath(QDir::current().absoluteFilePath(w));
    }
    return all;
}

void Player::load(const QStringList& what, bool play, int first) {
    QStringList words;
    const auto  files = known(what, &words);
    if (files.isEmpty()) {
        if (m_open)
            for (const auto& w : words)
                addWords(w);
        else if (!what.isEmpty())
            emit said(words.isEmpty() ? "There is nothing in it that can be played." : "Open a film first, then its subtitles.");
        return;
    }
    remember();
    m_list.clear();
    m_index = -1;
    add(files);
    m_later = words;
    pick(std::clamp(first, 0, int(m_list.size()) - 1), play);
}
void Player::add(const QStringList& what, int at) {
    QList<Entry> more;
    for (const auto& f : known(what))
        if (Media::isList(f)) {
            const auto inside = Lists::read(f);
            if (inside.isEmpty())                              // a stream in pieces has the same ending
                more << Entry{f, {}, -1};
            more += inside;
        } else
            more << Entry{f, {}, -1};
    at = at < 0 || at > m_list.size() ? int(m_list.size()) : at;
    if (m_list.size() + more.size() > Lists::MOST)
        more = more.mid(0, std::max<qsizetype>(0, Lists::MOST - m_list.size()));
    for (int i = 0; i < more.size(); ++i)
        m_list.insert(at + i, more[i]);
    if (m_index >= at)
        m_index += int(more.size());
    mix();
    emit listChanged();
}
void Player::pick(int index, bool play) {
    if (index < 0 || index >= m_list.size())
        return;
    remember();
    m_index    = index;
    m_playNext = play;
    m_failed   = 0;
    begin();
}
void Player::begin() {
    const auto& entry = m_list[m_index];
    m_cutter->forget();
    m_path  = entry.path;
    m_open  = m_film = m_cover = false;
    m_ended = m_waiting = false;
    m_at = m_length = m_resumed = m_rate = 0;
    m_a = m_b = -1, m_goal = -1, m_piece = -1, m_late = -1, m_again = false;
    m_wordFiles.clear(), m_wordFile.clear(), m_moved.clear();
    m_meta.clear(), m_video.clear(), m_audio.clear();
    m_voices.clear(), m_words.clear(), m_chapters.clear(), m_signs.clear();
    m_natural = {};
    m_trouble.clear(), m_art.clear();
    m_loading = true;
    if (!entry.remote() && !QFileInfo(m_path).isReadable()) {
        m_loading = false;
        m_trouble = QFileInfo::exists(m_path) ? QStringLiteral("“%1” may not be read.").arg(Media::name(m_path)) : QStringLiteral("“%1” is not there any more.").arg(Media::name(m_path));
        m_engine->command({"stop"});
    }
    m_direction = 1, m_choseVoice = m_choseWord = -1;
    m_loaded = m_path, m_ownSound.clear(), m_crop.clear();
    m_engine->set("play-direction", "forward");
    m_engine->set("video-crop", "");
    m_engine->set("video-rotate", 0);
    m_engine->set("glsl-shaders", m_shaders = QStringList());
    m_picture["bars"] = QVariantList();
    for (const auto* mark : {"ab-loop-a", "ab-loop-b"})
        m_engine->set(mark, "no");
    emit listChanged();
    emit fileChanged();
    emit naturalChanged();
    emit lengthChanged();
    emit atChanged();
    emit repeatChanged();
    emit tracksChanged();
    emit playingChanged();
    if (m_loading && m_ready) {
        // A file on the disk may not lead to other places. What the user typed in may, and it may take time.
        m_engine->set("demuxer-lavf-o", entry.remote() ? QVariantMap() : QVariantMap{{"protocol_whitelist", "file,crypto,data"}});
        QVariantMap options;
        const auto  before = m_memory && !isPrivate ? m_memory->of(m_path) : QVariantMap();
        m_resumed = !m_resumes ? 0 : Memory::resumeAt(before.value("at").toDouble(), before.value("length").toDouble());
        if (m_resumed > 0)
            options["start"] = QString::number(m_resumed, 'f', 3);
        if (before.contains("voice"))
            options["aid"] = before["voice"].toString();
        if (before.contains("word"))
            options["sid"] = before["word"].toInt() ? before["word"].toString() : QStringLiteral("no");
        m_engine->set("pause", !m_playNext);
        applySound(true);
        m_engine->command({"loadfile", m_path, "replace", -1, options});
    }
}
void Player::ready(bool works) {
    m_ready = works;
    if (!works) {
        m_trouble = "The graphics of this computer cannot show films.";
        emit fileChanged();
    } else if (m_loading)
        begin();
}
void Player::over(const QString& why) {
    if (why == "stop" || why == "eof")                         // with keep-open the end is said by eof-reached
        return;
    m_open = m_loading = false;
    m_trouble = remote() ? QStringLiteral("“%1” cannot be reached.").arg(Media::name(m_path)) : QFileInfo(m_path).size() == 0 ? QStringLiteral("“%1” is empty.").arg(Media::name(m_path)) : QStringLiteral("“%1” cannot be played: Photon does not know what is in it, or it is damaged.").arg(Media::name(m_path));
    emit fileChanged();
    emit playingChanged();
    if (const int n = next(1); n >= 0 && ++m_failed < m_list.size()) { // one bad file does not end the evening
        emit said(m_trouble);
        m_index = n;
        begin();
    }
}
void Player::close() {
    remember();
    m_engine->command({"stop"});
    m_cutter->forget();
    m_list.clear(), m_order.clear();
    m_index = -1;
    m_path.clear(), m_trouble.clear();
    m_open = m_film = m_cover = m_loading = false;
    m_natural = {}, m_length = m_at = 0;
    emit listChanged();
    emit fileChanged();
    emit naturalChanged();
    emit playingChanged();
}

void Player::drop(int index) {
    if (index < 0 || index >= m_list.size())
        return;
    if (m_list.size() == 1)
        return close();
    const bool now = index == m_index;
    m_list.removeAt(index);
    if (index < m_index || (now && m_index == m_list.size()))
        --m_index;
    mix();
    if (now)
        begin();
    else
        emit listChanged();
}
void Player::shift(int from, int to) {
    if (from == to || from < 0 || to < 0 || from >= m_list.size() || to >= m_list.size())
        return;
    m_list.move(from, to);
    if (m_index == from)
        m_index = to;
    else if (from < m_index && to >= m_index)
        --m_index;
    else if (from > m_index && to <= m_index)
        ++m_index;
    mix();
    emit listChanged();
}
void Player::mix() {
    m_order.resize(m_list.size());
    std::iota(m_order.begin(), m_order.end(), 0);
    if (!m_shuffle)
        return;
    std::shuffle(m_order.begin(), m_order.end(), *QRandomGenerator::global());
    if (const auto now = m_order.indexOf(m_index); now > 0)    // what plays now is the first
        m_order.swapItemsAt(0, now);
}
int Player::next(int by) const {
    if (m_list.isEmpty())
        return -1;
    auto n = m_order.indexOf(m_index) + by;
    if (m_loop == "all")
        n = (n + m_list.size()) % m_list.size();
    return n < 0 || n >= m_list.size() ? -1 : m_order.value(n, -1);
}
void Player::step(int by) {
    if (by < 0 && m_at > 3 && m_open)                          // first to its start, as every player does
        return go(0);
    if (const int n = next(by); n >= 0)
        pick(n, true);
    else if (by < 0)
        go(0);
}
void Player::setLoop(const QString& how) {
    m_loop = how;
    m_engine->set("loop-file", how == "one" ? QVariant("inf") : QVariant("no"));
    emit modeChanged();
    emit listChanged();
}
void Player::setShuffle(bool on) {
    m_shuffle = on;
    mix();
    emit modeChanged();
    emit listChanged();
}
bool Player::saveList(const QString& path) const {
    QSaveFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(Lists::write(m_list, QFileInfo(path).absolutePath())) > 0 && f.commit();
}

void Player::remember() {
    if (!m_memory || isPrivate || !m_open || m_path.isEmpty() || m_length <= 0 || m_cutter->active())
        return;
    QVariantMap what{{"at", m_ended ? 0. : m_at}, {"length", m_length}, {"title", title()}, {"film", m_film}};
    if (m_choseVoice >= 0) what["voice"] = m_choseVoice;
    if (m_choseWord >= 0) what["word"] = m_choseWord;
    m_memory->keep(m_path, what);
}

// ---- what the engine says -------------------------------------------------------------------------------------------------

void Player::heard(const QString& name, const QVariant& value) {
    if (name == "time-pos") {
        if (!value.isValid() || !m_open)
            return;
        const double t = filmTime(value.toDouble());
        if (m_goal >= 0) {                                     // on the way: the old times still come in
            if (std::abs(t - m_goal) > 1.5 && m_since.elapsed() < 1500 && !m_scrub.isActive())
                return;
            if (!m_scrub.isActive() && !m_scrubbing)
                m_goal = -1;
            if (m_scrubbing)                                   // the hand says where it is
                return;
        }
        m_at = std::clamp(t, 0., std::max(m_length, t));
        applyPiece();
        emit atChanged();
    } else if (name == "duration") {
        if (m_cutter->active())
            return;
        m_length = std::max(0., value.toDouble());
        m_cutter->start(m_path, m_length);
        if (m_index >= 0 && m_index < m_list.size() && m_length > 0)
            m_list[m_index].length = m_length;
        emit lengthChanged();
    } else if (name == "pause") {
        m_paused = value.toBool();
        emit playingChanged();
    } else if (name == "eof-reached") {
        m_ended = value.toBool() && m_open;
        if (m_ended && next(1) >= 0 && m_loop != "one" && !m_cutter->active() && (m_list.size() > 1 || m_loop == "all")) {
            if (m_list.size() == 1)
                go(0), play(true);
            else
                pick(next(1), true);
            return;
        }
        if (m_ended)
            m_at = m_length, emit atChanged();
        emit playingChanged();
    } else if (name == "paused-for-cache") {
        m_waiting = value.toBool();
        emit playingChanged();
    } else if (name == "track-list")
        tracks(value.toList());
    else if (name == "chapter-list") {
        if (m_loaded != m_path)                                // a cut film: the engine knows of none, but we do
            return;
        m_signs.clear();
        for (const auto& c : value.toList()) {
            const auto m = c.toMap();
            m_signs << QVariantMap{{"title", m["title"].toString().isEmpty() ? QStringLiteral("Chapter %1").arg(m_signs.size() + 1) : m["title"].toString()}, {"time", m["time"].toDouble()}};
        }
        arrange();
    } else if (name == "video-params") {
        m_video = value.toMap();
        shape();
    } else if (name == "audio-params") {
        m_audio = value.toMap();                               // empty while there is no sound: then there is no filter either
        if (const int now = m_audio.value("channel-count").toInt(); now > 0 && std::exchange(m_channels, now) != now)
            applySound(true);
    } else if (name == "container-fps") {
        m_rate = value.toDouble();
        emit fileChanged();
    } else if (name == "metadata") {
        m_meta.clear();
        const auto all = value.toMap();
        for (auto it = all.begin(); it != all.end(); ++it)
            m_meta[it.key().toLower()] = it.value();
        emit fileChanged();
    }
    if (m_inspecting && name != "time-pos" && !m_told.isActive())
        m_told.start();
}

void Player::tracks(const QVariantList& all) {
    m_voices.clear(), m_words.clear();
    m_film = m_cover = false;
    m_word2 = 0;
    for (const auto& v : all) {
        const auto t    = v.toMap();
        const auto type = t["type"].toString();
        if (type == "video") {
            (t["albumart"].toBool() || t["image"].toBool() ? m_cover : m_film) = true;
            continue;
        }
        const auto  lang = tongue(t["lang"].toString()), beside = t["external-filename"].toString(), file = m_moved.value(beside, beside), name = file == beside ? t["title"].toString() : QString();
        auto&       to   = type == "audio" ? m_voices : m_words;
        const auto  what = !lang.isEmpty() ? lang : t["external"].toBool() ? Media::name(file) : !name.isEmpty() ? name : QStringLiteral("Track %1").arg(to.size() + 1);
        QStringList more;
        if (!lang.isEmpty() && !name.isEmpty() && name != lang)
            more << name;
        more << codec(t["codec"].toString());
        if (type == "audio")
            more << channels(t["demux-channel-count"].toInt());
        if (t["forced"].toBool())
            more << "forced";
        more.removeAll(QString());
        to << QVariantMap{{"id", t["id"].toInt()}, {"name", what}, {"detail", more.join(", ")}, {"on", t["selected"].toBool() && t.value("main-selection", 0).toInt() == 0}, {"external", t["external"].toBool()}, {"file", file}, {"codec", t["codec"]}};
        if (type == "sub" && t["selected"].toBool() && t.value("main-selection", 0).toInt() == 1)
            m_word2 = t["id"].toInt();
    }
    // Those beside the film come back in any order after an edit: here they keep theirs.
    const auto place = [&](const QVariant& w) { return w.toMap()["external"].toBool() ? 1 + m_wordFiles.indexOf(w.toMap()["file"].toString()) : -1; };
    std::stable_sort(m_words.begin(), m_words.end(), [&](const QVariant& a, const QVariant& b) { return place(a) < place(b); });
    emit tracksChanged();
    emit fileChanged();
}

// The size of the picture as one sees it: w × h pixels that need not be square, turned, and without what is cut off.
void Player::shape() {
    double w = m_video.value("w").toDouble() * m_video.value("par", 1).toDouble(), h = m_video.value("h").toDouble();
    if (m_video.value("rotate").toInt() % 180)
        std::swap(w, h);
    m_raw = {int(std::lround(w)), int(std::lround(h))};
    QRectF seen(0, 0, 1, 1);
    if (const auto& f = m_cutter->film(); m_cutter->active() && f.cropped() && !m_cutter->cropping())
        seen = f.crop;
    else if (const auto b = m_picture["bars"].toList(); b.size() == 4)
        seen = {b[0].toDouble(), b[1].toDouble(), b[2].toDouble(), b[3].toDouble()};
    // mpv takes the crop in pixels of the file: before the turn and the mirror.
    auto       r    = seen;
    const auto& film = m_cutter->film();
    if (film.mirror) r.moveLeft(1 - r.right());
    if (film.upside) r.moveTop(1 - r.bottom());
    for (int n = 0; n < m_video.value("rotate").toInt() % 360; n += 90) // back by a quarter: (x, y) comes from (y, 1 − x)
        r = QRectF(r.y(), 1 - r.x() - r.width(), r.height(), r.width());
    const double fw = m_video.value("w").toDouble(), fh = m_video.value("h").toDouble();
    const auto   crop = seen == QRectF(0, 0, 1, 1) || fw < 1 ? QString() : QStringLiteral("%1x%2+%3+%4").arg(std::lround(r.width() * fw)).arg(std::lround(r.height() * fh)).arg(std::lround(r.x() * fw)).arg(std::lround(r.y() * fh));
    if (crop != m_crop)
        m_engine->set("video-crop", m_crop = crop);
    // The engine mirrors the picture before it turns it, and leaves the subtitles to be read.
    const bool  side = m_video.value("rotate").toInt() % 180;
    QStringList shaders;
    if (side ? film.upside : film.mirror) shaders << folder + "/mirror.glsl";
    if (side ? film.mirror : film.upside) shaders << folder + "/upside.glsl";
    if (shaders != m_shaders)
        m_engine->set("glsl-shaders", m_shaders = shaders);
    const QSize now(int(std::lround(w * seen.width())), int(std::lround(h * seen.height())));
    if (now != m_natural) {
        m_natural = now;
        emit naturalChanged();
    }
}

// ---- time ------------------------------------------------------------------------------------------------------------------

// The engine plays the pieces one after the other at their own speed; film time counts what comes out.
double Player::filmTime(double t) const {
    if (!m_cutter->active())
        return t;
    double film = 0;
    for (const auto& p : m_cutter->film().pieces) {
        if (t < p.to - p.from)
            return film + std::max(0., t) / p.speed;
        t -= p.to - p.from, film += p.length();
    }
    return film;
}
double Player::engineTime(double t) const {
    if (!m_cutter->active())
        return t;
    double engine = 0;
    for (const auto& p : m_cutter->film().pieces) {
        if (t < p.length())
            return engine + std::max(0., t) * p.speed;
        t -= p.length(), engine += p.to - p.from;
    }
    return engine;
}

void Player::play(bool on) {
    if (!m_open)
        return;
    if (on && m_ended)
        go(m_a >= 0 ? m_a : 0);
    if (on && m_direction < 0)
        turnAround(1);
    if (m_paused == !on)
        return;
    m_engine->set("pause", !on);
    m_paused = !on;                                            // it will say so too, a moment later
    if (!on)
        remember();
    emit playingChanged();
}
void Player::turnAround(int way) {
    if (m_direction == way)
        return;
    m_direction = way;
    m_engine->set("play-direction", way > 0 ? "forward" : "backward");
    emit speedChanged();
}
void Player::shuttle(int way) {
    if (!m_open)
        return;
    if (way == 0) {
        if (m_speed != 1 || m_direction < 0)
            setSpeed(1), turnAround(1);
        return play(false);
    }
    if (playing() && way == m_direction)                       // the same key again: twice as fast
        return setSpeed(std::min(4., std::max(1., m_speed) * 2));
    turnAround(way);
    setSpeed(1);
    if (m_paused) {
        m_engine->set("pause", false);
        m_paused = false;
        emit playingChanged();
    }
}
void Player::setSpeed(double s) {
    s = std::clamp(std::round(s * 100) / 100, 0.25, 4.);
    if (s == m_speed)
        return;
    m_speed = s;
    applySpeed();
    emit speedChanged();
}
void Player::go(double to, bool exact) {
    if (!m_open || !std::isfinite(to))
        return;
    to     = std::clamp(to, 0., std::max(0., m_length));
    m_goal = to;
    m_late = m_again ? to : -1;
    m_since.start();
    m_scrubbing = !exact;
    if (exact) {
        m_scrub.stop();
        m_engine->command({"seek", engineTime(to), "absolute+exact"});
    } else if (!m_scrub.isActive()) {                          // while it is dragged: often enough, and to pictures that are found quickly
        m_engine->command({"seek", engineTime(to), "absolute+keyframes"});
        m_scrub.start(60);
    }
    m_at = to;
    if (m_ended && to < m_length)
        m_ended = false, emit playingChanged();
    applyPiece();
    emit atChanged();
    emit jumped(to);
}
void Player::frame(int by) {
    if (!m_open || !m_film)
        return jump(by * 0.1);
    m_goal = -1, m_scrubbing = false;
    m_engine->command({by > 0 ? "frame-step" : "frame-back-step"});
}
// Where the chapters of the file lie in the film as it is cut: those that were cut away are not there.
void Player::arrange() {
    m_chapters.clear();
    if (!m_cutter->active())
        m_chapters = m_signs;
    else {
        double start = 0;
        for (const auto& p : m_cutter->film().pieces) {
            for (const auto& s : std::as_const(m_signs))
                if (const auto m = s.toMap(); p.source == m_path && m["time"].toDouble() >= p.from && m["time"].toDouble() < p.to)
                    m_chapters << QVariantMap{{"title", m["title"]}, {"time", start + (m["time"].toDouble() - p.from) / p.speed}};
            start += p.length();
        }
    }
    emit tracksChanged();
    nameChapter();
}
void Player::nameChapter() {
    int now = -1;
    for (int i = 0; i < m_chapters.size() && m_chapters[i].toMap()["time"].toDouble() <= m_at + 0.02; ++i)
        now = i;
    if (now != m_chapter)
        m_chapter = now, emit chapterChanged();
}
void Player::goChapter(int by) {
    if (m_chapters.isEmpty())
        return step(by);
    // Back leads to the start of this one first, and further only near it.
    const bool inside = by < 0 && m_chapter >= 0 && m_at - m_chapters[m_chapter].toMap()["time"].toDouble() > 3;
    const int  to     = m_chapter + (inside ? 0 : by);
    if (to >= m_chapters.size())
        step(1);
    else
        go(to < 0 ? 0 : m_chapters[to].toMap()["time"].toDouble());
}
void Player::mark(const QString& which, double at) {
    if (which == "a")
        m_a = at < 0 ? m_at : at;
    else if (which == "b")
        m_b = at < 0 ? m_at : at;
    else
        m_a = m_b = -1;
    if (m_a >= 0 && m_b >= 0 && m_b < m_a)
        std::swap(m_a, m_b);
    if (m_a >= 0 && m_b >= 0 && m_b - m_a < Film::LEAST)
        m_b = -1;
    if (m_b >= 0 && m_a < 0)
        m_a = 0;
    m_engine->set("ab-loop-a", m_a < 0 ? QVariant("no") : QVariant(engineTime(m_a)));
    m_engine->set("ab-loop-b", m_b < 0 ? QVariant("no") : QVariant(engineTime(m_b)));
    emit repeatChanged();
}
double Player::timeOf(const QString& text) const { return Media::seconds(text, m_length, m_at); }

// The edited film has changed: the engine plays its pieces as one, and stays where it was.
void Player::reload() {
    const auto& f = m_cutter->film();
    if (!m_open)
        return;
    const auto edl = m_cutter->active() && f.pieces != Film::of(m_path, m_cutter->sourceLength()).pieces ? f.edl() : m_path;
    m_engine->set("video-rotate", f.turn);
    const double length = m_cutter->active() ? f.length() : m_cutter->sourceLength();
    if (std::abs(length - m_length) > 1e-6) {
        m_length = length;
        emit lengthChanged();
    }
    arrange();
    if (edl != m_loaded) {
        m_loaded = edl;
        m_at     = std::min(m_at, m_length);
        m_goal   = m_at;
        m_since.start();
        m_scrubbing = false;
        m_piece     = -1;
        if (!std::exchange(m_again, true)) {                   // of an edit right after the last one nothing is known yet
            for (const auto& v : std::as_const(m_words))
                if (const auto w = v.toMap(); w["external"].toBool()) {
                    if (const auto file = w["file"].toString(); !m_wordFiles.contains(file))
                        m_wordFiles << file;
                    if (const auto file = w["file"].toString(); w["on"].toBool() || file == m_wordFile)
                        m_wordFile = w["on"].toBool() ? file : QString();
                }
        }
        m_late = -1;
        applySound(true);
        // A film may not lead to other files. Our own list of pieces may: it is nothing else.
        m_engine->command({"loadfile", edl, "replace", -1, QVariantMap{{"start", QString::number(engineTime(std::max(0., m_at - 0.001)), 'f', 3)}, {"access-references", edl == m_path ? "no" : "yes"}}});
    } else if (f.sound != m_ownSound) {
        applySound(true);
        if (f.sound.isEmpty())
            m_engine->set("aid", 1);
        else
            m_engine->command({"audio-add", f.sound, "select"});
    }
    m_ownSound = f.sound;
    m_engine->set("audio-delay", m_sound["delay"].toDouble() - (f.sound.isEmpty() ? 0 : f.soundAt));
    if (m_a >= 0)
        mark("");                                              // those times mean something else now
    shape();
    m_piece = -1;
    applyPiece();
    emit atChanged();
}
void Player::applyPiece() {                                    // each piece has its own speed and its own loudness
    if (!m_cutter->active()) {
        if (m_piece != -1)
            m_piece = -1, applySpeed(), applyGain();
        return;
    }
    const int piece = m_cutter->film().at(m_at).piece;
    if (piece != m_piece)
        m_piece = piece, applySpeed();
    applyGain();
}
void Player::applySpeed() {
    const auto& f = m_cutter->film();
    m_engine->set("speed", m_speed * (m_cutter->active() && m_piece >= 0 && m_piece < f.pieces.size() ? f.pieces[m_piece].speed : 1));
}

// ---- sound -----------------------------------------------------------------------------------------------------------------

// A slider that is moved by the same way should be louder by the same feeling: the gain is the cube of its place, as in
// mpv. Up to 1 the engine's own volume does it; what is above is a filter, with a limiter behind it.
void Player::applyGain() {
    double gain = std::pow(m_volume, 3);
    if (m_cutter->active())
        gain *= m_cutter->gainAt(m_at);
    if (std::abs(gain - m_applied) < 0.004 * std::max(gain, 0.05) && gain > 0)
        return;
    const bool above = gain > 1 || m_applied > 1;
    m_applied        = gain;
    m_engine->set("volume", 100 * std::cbrt(std::min(1., gain)));
    if (above)
        applySound();
}
// A running filter is told its new numbers, which is not heard as a gap. But the engine builds new filters for each film and
// each voice, from what it was given as a whole (`m_graph`): then that has to be right too.
void Player::applySound(bool whole) {
    auto how    = m_sound;
    how["gain"] = std::max(1., m_applied);
    if (!how["even"].toBool())
        how["level"] = 0.;
    const auto chain = Sound::chain(how, m_channels);
    const bool none  = !m_open || m_loading || m_again || m_audio.isEmpty(); // no filter runs that could be told
    if (chain.shape != m_chain || ((whole || none) && chain.graph != m_graph)) {
        m_chain = chain.shape, m_graph = chain.graph;
        m_engine->set("af", chain.graph.isEmpty() ? QVariantList() : QVariantList{QVariantMap{{"name", "lavfi"}, {"label", "photon"}, {"enabled", true}, {"params", QVariantMap{{"graph", chain.graph}}}}});
    } else if (!whole && !none)
        for (const auto& w : chain.words)
            m_engine->command({"af-command", "photon", w.command, w.argument, w.target});
}
void Player::setVolume(double v) {
    m_volume = std::clamp(v, 0., 2.);
    if (m_muted && v > 0)
        setMuted(false);
    applyGain();
    emit volumeChanged();
}
void Player::setMuted(bool on) {
    m_muted = on;
    m_engine->set("mute", on);
    emit volumeChanged();
}
void Player::setSound(const QString& name, const QVariant& value) {
    if (!SOUND.contains(name) || m_sound[name] == value)
        return;
    m_sound[name] = value;
    if (name == "preset") {
        for (const auto& p : Sound::presets())
            if (p.toMap()["id"] == value)
                m_sound["bands"] = p.toMap()["bands"];
    } else if (name == "bands")
        m_sound["preset"] = "own";
    if (name == "delay")
        m_engine->set("audio-delay", value.toDouble() - (m_cutter->active() && !m_cutter->film().sound.isEmpty() ? m_cutter->film().soundAt : 0));
    else
        applySound();
    emit soundChanged();
}
QVariantList Player::bandNames() {
    QVariantList all;
    for (const int b : Sound::BANDS)
        all << (b < 1000 ? QString::number(b) : QStringLiteral("%1k").arg(b / 1000));
    return all;
}

void Player::useVoice(int id) { m_choseVoice = id, applySound(true), m_engine->set("aid", id > 0 ? QVariant(id) : QVariant("no")); }
void Player::useWord(int id) {
    m_choseWord = id;
    m_engine->set("sid", id > 0 ? QVariant(id) : QVariant("no"));
    if (id > 0 && !m_lettering["shown"].toBool())
        setLettering("shown", true);
}
void Player::useWord2(int id) { m_engine->set("secondary-sid", id > 0 ? QVariant(id) : QVariant("no")), m_word2 = std::max(0, id), emit tracksChanged(); }
void Player::addWords(const QString& path) {
    const auto file = path.startsWith("file:") ? QUrl(path).toLocalFile() : path;
    if (!m_open || !QFileInfo(file).isReadable())
        return;
    if (!m_wordFiles.contains(file))
        m_wordFiles << file;
    m_wordFile = file;
    if (!m_again)
        putWords(file, true);
    emit said(QStringLiteral("Subtitles: %1").arg(Media::name(file)));
}
// In an edited film they come at other times. The engine counts without the speed of the pieces: it plays them faster itself.
void Player::putWords(const QString& file, bool shown) {
    auto show = file;
    if (m_loaded == m_path) {                                  // the engine finds those of the same name itself
        for (const auto& w : std::as_const(m_words))
            if (!shown && w.toMap()["file"] == file)
                return;
    } else {
        QFile f(file);
        if (QFileInfo(file).suffix().compare("srt", Qt::CaseInsensitive) || !f.open(QIODevice::ReadOnly)) {
            if (!m_moved.contains(file))
                m_moved[file] = file, emit said(QStringLiteral("“%1” is seen again when the film is saved.").arg(QFileInfo(file).fileName()));
            return;
        }
        auto film = m_cutter->film();
        for (auto& p : film.pieces)
            p.speed = 1;
        if (!m_scratch)
            m_scratch = std::make_unique<QTemporaryDir>();
        show = m_scratch->filePath(QStringLiteral("%1.srt").arg(m_wordFiles.indexOf(file)));
        QFile to(show);
        if (const auto moved = Bake::words(f.read(16 << 20), film, m_path); moved.isEmpty() || !to.open(QIODevice::WriteOnly) || to.write(moved) != moved.size())
            return;
        m_moved[show] = file;
    }
    m_engine->command({"sub-add", show, shown ? "cached" : "auto"}); // "cached": one that is there already is taken
}

// ---- picture ---------------------------------------------------------------------------------------------------------------

void Player::setPicture(const QString& name, const QVariant& value) {
    if (!PICTURE.contains(name) || m_picture[name] == value)
        return;
    m_picture[name] = value;
    applyPicture(name);
    emit pictureChanged();
}
void Player::applyPicture(const QString& name) {
    const auto v = m_picture[name];
    if (name == "brightness" || name == "contrast" || name == "saturation" || name == "gamma" || name == "hue")
        m_engine->set(name, int(std::lround(std::clamp(v.toDouble(), -1., 1.) * 100)));
    else if (name == "sharp")
        m_engine->set("sharpen", v.toDouble());
    else if (name == "deinterlace")
        m_engine->set("deinterlace", v.toString());
    else if (name == "aspect")
        m_engine->set("video-aspect-override", v.toString().isEmpty() ? QStringLiteral("no") : v.toString());
    else if (name == "fill")
        m_engine->set("panscan", v.toBool() ? 1. : 0.);
    else if (name == "tone")                                   // how light above that of the screen is brought down to it
        m_engine->set("tone-mapping", v.toString());
    else if (name == "scaling") {
        const auto how = v.toString();
        m_engine->set("scale", how == "sharp" ? "ewa_lanczossharp" : how == "exact" ? "nearest" : "spline36");
        m_engine->set("cscale", how == "sharp" ? "ewa_lanczossoft" : "bilinear");
        m_engine->set("dscale", how == "exact" ? "nearest" : "mitchell");
        m_engine->set("correct-downscaling", how != "exact");
        m_engine->set("deband", how == "sharp");
    } else if (name == "smooth") {                             // between two pictures of the film, both are blended for as long as each is seen
        m_engine->set("interpolation", v.toBool());
        m_engine->set("tscale", "oversample");
        m_engine->set("video-sync", v.toBool() ? "display-resample" : "audio");
    } else if (name == "bars")
        shape();
}
void Player::resetPicture() {
    for (const auto* name : {"brightness", "contrast", "saturation", "gamma", "hue", "sharp", "aspect", "bars"})
        setPicture(name, PICTURE[name]);
}
void Player::rotate(int by) { m_cutter->rotate(by); }
QImage Player::still() { return m_open ? m_cutter->finished(m_engine->still(), m_at) : QImage(); }

void Player::setLettering(const QString& name, const QVariant& value) {
    if (!LETTERING.contains(name) || m_lettering[name] == value)
        return;
    m_lettering[name] = value;
    applyLettering(name);
    emit letteringChanged();
}
void Player::applyLettering(const QString& name) {
    const auto v = m_lettering[name];
    if (name == "size")
        m_engine->set("sub-scale", v.toDouble());
    else if (name == "place") {                                // 0: at the top, 1: at the bottom
        m_engine->set("sub-pos", int(std::lround(v.toDouble() * 100)));
        m_engine->set("secondary-sub-pos", v.toDouble() < 0.5 ? 100 : 0);
    } else if (name == "colour")
        m_engine->set("sub-color", v.toString());
    else if (name == "back") {
        m_engine->set("sub-border-style", v == "box" ? "background-box" : "outline-and-shadow");
        m_engine->set("sub-back-color", v == "box" ? "#b0000000" : "#80000000");
        m_engine->set("sub-shadow-offset", v == "box" ? 4. : v == "shadow" ? 1.2 : 0.);
        m_engine->set("sub-outline-size", v == "box" ? 0. : v == "outline" ? 2.4 : 1.);
    } else if (name == "delay")
        m_engine->set("sub-delay", v.toDouble());
    else if (name == "delay2")
        m_engine->set("secondary-sub-delay", v.toDouble());
    else if (name == "shown") {
        m_engine->set("sub-visibility", v.toBool());
        m_engine->set("secondary-sub-visibility", v.toBool());
    } else if (name == "own")                                  // our look also for those that bring one along
        m_engine->set("sub-ass-override", v.toBool() ? "force" : "scale");
}

void Player::recall(const QVariantMap& settings) {
    const auto sound = settings["sound"].toMap(), picture = settings["picture"].toMap(), lettering = settings["lettering"].toMap();
    for (auto it = sound.begin(); it != sound.end(); ++it)
        if (it.key() != "level" && it.key() != "delay" && it.key() != "preset")
            setSound(it.key(), it.value());
    if (const auto p = sound["preset"].toString(); !p.isEmpty())
        m_sound["preset"] = p;
    for (const auto* name : {"deinterlace", "scaling", "tone", "smooth"}) // what belongs to the screen; the rest belongs to a film
        if (picture.contains(name))
            setPicture(name, picture[name]);
    for (auto it = lettering.begin(); it != lettering.end(); ++it)
        if (!it.key().startsWith("delay"))
            setLettering(it.key(), it.value());
    if (settings.contains("volume"))
        setVolume(std::min(1., settings["volume"].toDouble())); // never louder than normal by surprise
    emit soundChanged();
}

// ---- facts -----------------------------------------------------------------------------------------------------------------

void Player::setInspecting(bool on) {
    if (on && !m_watched)
        m_engine->watch({"video-bitrate", "audio-bitrate", "estimated-vf-fps"}), m_watched = true;
    m_inspecting = on;
    emit factsChanged();
}
QVariantList Player::facts() const {
    if (!m_inspecting || !m_open)
        return {};
    const auto   get = [this](const char* n) { return m_engine->get(n); };
    QVariantList all, general, video, light, sound, now;
    const auto   row = [](QVariantList& to, const char* name, const QString& value) { if (!value.isEmpty()) to << QVariant(QVariantList{name, value}); };
    const auto   part = [&](const char* title, const QVariantList& rows) { if (!rows.isEmpty()) all << QVariantMap{{"title", title}, {"rows", rows}}; };
    QVariantMap  v, a;
    for (const auto& t : get("track-list").toList())
        if (const auto m = t.toMap(); m["selected"].toBool())
            (m["type"] == "video" ? v : m["type"] == "audio" ? a : v) = m["type"] == "sub" ? v : m;
    const double size = get("file-size").toDouble();
    row(general, "Name", m_path.section('/', -1));
    row(general, "Folder", remote() ? QString() : Media::place(m_path));
    row(general, "Format", get("file-format").toString().section(',', 0, 0).toUpper());
    row(general, "Size", size > 0 ? Media::size(size) : QString());
    row(general, "Length", m_length > 0 ? Media::clock(m_length, 2) : QStringLiteral("Live"));
    row(general, "Data rate", size > 0 && m_length > 0 ? Media::rate(size * 8 / m_length) : QString());
    part("File", general);
    if (m_film) {
        const auto w = m_video["w"].toInt(), h = m_video["h"].toInt();
        row(video, "Codec", QStringList{codec(v["codec"].toString()), v["codec-profile"].toString()}.join(' ').trimmed());
        row(video, "Resolution", w ? QStringLiteral("%1 × %2").arg(w).arg(h) : QString());
        row(video, "Shape", Media::ratio(m_raw.width(), m_raw.height()));
        row(video, "Frame rate", m_rate > 0 ? QStringLiteral("%1 fps").arg(QString::number(m_rate, 'f', std::abs(m_rate - std::round(m_rate)) < 0.001 ? 0 : 3)) : QString());
        const auto form = m_video["pixelformat"].toString(), below = m_video["hw-pixelformat"].toString(), real = below.isEmpty() ? form : below;
        row(video, "Depth", real.isEmpty() ? QString() : QStringLiteral("%1 bit").arg(real.contains("12") && !real.contains("nv12") ? 12 : real.contains("10") ? 10 : 8));
        row(video, "Sampling", real.contains("444") ? "4:4:4" : real.contains("422") ? "4:2:2" : real.contains("420") || real.contains("nv12") || real.contains("p010") ? "4:2:0" : real);
        row(video, "Data rate", get("video-bitrate").toDouble() > 0 ? Media::rate(get("video-bitrate").toDouble()) : QString());
        part("Picture", video);
        const auto gamma = m_video["gamma"].toString();
        row(light, "Primaries", m_video["primaries"].toString().toUpper());
        row(light, "Matrix", m_video["colormatrix"].toString().toUpper());
        row(light, "Transfer", gamma == "pq" ? "PQ (SMPTE 2084)" : gamma == "hlg" ? "HLG" : gamma.toUpper());
        row(light, "Range", m_video["colorlevels"].toString() == "full" ? "Full (0–255)" : "Video (16–235)");
        row(light, "HDR", gamma == "pq" || gamma == "hlg" ? QStringLiteral("Yes, brought down to this screen") : QStringLiteral("No"));
        row(light, "Brightest", m_video.contains("max-luma") && m_video["max-luma"].toDouble() > 0 && gamma == "pq" ? QStringLiteral("%1 cd/m²").arg(std::lround(m_video["max-luma"].toDouble())) : QString());
        row(light, "Brightest pixel", m_video["max-cll"].toDouble() > 0 ? QStringLiteral("%1 cd/m²").arg(std::lround(m_video["max-cll"].toDouble())) : QString());
        part("Colour", light);
    }
    if (!m_voices.isEmpty()) {
        row(sound, "Codec", codec(a["codec"].toString()));
        row(sound, "Channels", channels(m_audio["channel-count"].toInt()));
        row(sound, "Sample rate", m_audio["samplerate"].toDouble() > 0 ? QStringLiteral("%1 kHz").arg(m_audio["samplerate"].toDouble() / 1000) : QString());
        row(sound, "Data rate", get("audio-bitrate").toDouble() > 0 ? Media::rate(get("audio-bitrate").toDouble()) : QString());
        row(sound, "Delay", m_sound["delay"].toDouble() != 0 ? signedText(m_sound["delay"].toDouble(), 2) + " s" : QString());
        part("Sound", sound);
    }
    if (m_film) {
        const auto hw = get("hwdec-current").toString();
        row(now, "Decoding", hw.isEmpty() || hw == "no" ? QStringLiteral("By the processor") : QStringLiteral("By the graphics (%1)").arg(hw.startsWith("vaapi") ? "VA-API" : hw));
        row(now, "Pictures shown", get("estimated-vf-fps").toDouble() > 0 ? QStringLiteral("%1 per second").arg(get("estimated-vf-fps").toDouble(), 0, 'f', 2) : QString());
        row(now, "Pictures dropped", QString::number(get("frame-drop-count").toInt() + get("decoder-frame-drop-count").toInt()));
        // Time runs in the film at another rate than here: Δt here = Δt in the film / speed.
        row(now, "Time", m_speed == 1 ? QStringLiteral("1 s takes 1 s") : QStringLiteral("1 s takes %1 s").arg(1 / m_speed, 0, 'g', 3));
        part("Playing", now);
    }
    return all;
}
