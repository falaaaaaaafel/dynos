#include "Mpris.hpp"
#include "Media.hpp"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QUrl>
#include <cmath>

namespace {
    constexpr auto PATH = "/org/mpris/MediaPlayer2", PLAYER = "org.mpris.MediaPlayer2.Player";
    qlonglong      micro(double seconds) { return std::isfinite(seconds) ? qlonglong(std::llround(seconds * 1e6)) : 0; }
}

Mpris::Mpris(Recorder* r, QObject* parent) : QObject(parent), recorder(r) {
    new MprisRoot(this);
    new MprisPlayer(this);
    if (r)
        connect(r, &Recorder::stateChanged, this, [this] { if (recording()) enter(); tell(); });
}
void Mpris::enter() {
    auto bus = QDBusConnection::sessionBus();
    if (m_in || !bus.isConnected())
        return;
    m_in = bus.registerObject(PATH, this, QDBusConnection::ExportAdaptors) && (bus.registerService("org.mpris.MediaPlayer2.photon") || bus.registerService(QStringLiteral("org.mpris.MediaPlayer2.photon.instance%1").arg(QCoreApplication::applicationPid())));
}
bool Mpris::recording() const { return recorder && (recorder->state() == "recording" || recorder->state() == "paused"); }

void Mpris::setPlayer(Player* p) {
    if (p == m_player)
        return;
    if (m_player)
        m_player->disconnect(this);
    m_player = p;
    if (p) {
        for (const auto signal : {&Player::fileChanged, &Player::playingChanged, &Player::volumeChanged, &Player::modeChanged, &Player::speedChanged, &Player::lengthChanged, &Player::listChanged})
            connect(p, signal, this, [this] { if (m_player->open()) enter(); tell(); });
        connect(p, &Player::jumped, this, [this](double at) { if (!recording()) emit seeked(micro(at)); });
    }
    tell();
}

QVariantMap Mpris::metadata() const {
    const auto track = [](const QString& of) { return QVariant::fromValue(QDBusObjectPath("/org/dynos/Photon/track/" + QString::fromLatin1(QCryptographicHash::hash(of.toUtf8(), QCryptographicHash::Md5).toHex()))); };
    if (recording())
        return {{"mpris:trackid", track("recording")}, {"xesam:title", recorder->state() == "paused" ? "Recording paused" : "Recording"}, {"xesam:artist", QStringList{"Photon"}}};
    if (!m_player || !m_player->open())
        return {{"mpris:trackid", QVariant::fromValue(QDBusObjectPath("/org/mpris/MediaPlayer2/TrackList/NoTrack"))}};
    // In private mode nobody is told what it is.
    QVariantMap m{{"mpris:trackid", track(m_player->path())}, {"mpris:length", micro(m_player->length())}, {"xesam:title", m_player->isPrivate ? QStringLiteral("Private") : m_player->title()}};
    if (!m_player->isPrivate) {
        m["xesam:url"] = Media::isAddress(m_player->path()) ? m_player->path() : QString::fromLatin1(QUrl::fromLocalFile(m_player->path()).toEncoded());
        if (!m_player->artist().isEmpty())
            m["xesam:artist"] = QStringList{m_player->artist()};
        if (!m_player->picturePath().isEmpty())
            m["mpris:artUrl"] = QString::fromLatin1(QUrl::fromLocalFile(m_player->picturePath()).toEncoded());
    }
    return m;
}
QVariantMap Mpris::all() const {
    const bool rec = recording(), on = m_player && m_player->open();
    return {{"PlaybackStatus", rec ? recorder->state() == "paused" ? "Paused" : "Playing" : !on ? "Stopped" : m_player->playing() ? "Playing" : "Paused"},
        {"LoopStatus", !on || m_player->property("loop").toString().isEmpty() ? "None" : m_player->property("loop").toString() == "one" ? "Track" : "Playlist"}, {"Rate", on ? m_player->speed() : 1.}, {"Shuffle", on && m_player->property("shuffle").toBool()},
        {"Volume", on ? m_player->volume() : 1.}, {"CanGoNext", !rec && on && m_player->hasNext()}, {"CanGoPrevious", !rec && on}, {"CanPlay", rec || on}, {"CanPause", rec || on}, {"CanSeek", !rec && on && m_player->length() > 0}, {"Metadata", metadata()}};
}
QVariantMap Mpris::changes(const QVariantMap& before, const QVariantMap& now) {
    QVariantMap out;
    for (auto it = now.begin(); it != now.end(); ++it)
        if (before.value(it.key()) != it.value() || !before.contains(it.key()))
            out.insert(it.key(), it.value());
    return out;
}
void Mpris::tell() {
    if (!m_in)
        return;
    const auto now = all(), more = changes(m_told, now);
    m_told = now;
    if (more.isEmpty())
        return;
    auto signal = QDBusMessage::createSignal(PATH, "org.freedesktop.DBus.Properties", "PropertiesChanged");
    signal << QString(PLAYER) << more << QStringList();
    QDBusConnection::sessionBus().send(signal);
}

MprisPlayer::MprisPlayer(Mpris* m) : QDBusAbstractAdaptor(m), m_mpris(m) { connect(m, &Mpris::seeked, this, &MprisPlayer::Seeked); }
qlonglong MprisPlayer::position() const { return m_mpris->recording() ? micro(m_mpris->recorder->seconds()) : p() ? micro(p()->at()) : 0; }
void MprisPlayer::setLoop(const QString& how) { if (p()) p()->setLoop(how == "Track" ? "one" : how == "Playlist" ? "all" : ""); }
void MprisPlayer::setRate(double r) { if (p()) r == 0 ? p()->play(false) : p()->setSpeed(r); }
void MprisPlayer::setShuffle(bool on) { if (p()) p()->setShuffle(on); }
void MprisPlayer::setVolume(double v) { if (p()) p()->setVolume(std::clamp(v, 0., 1.)); } // others may not go above what is normal
void MprisPlayer::Next() { if (p() && !m_mpris->recording()) p()->step(1); }
void MprisPlayer::Previous() { if (p() && !m_mpris->recording()) p()->step(-1); }
void MprisPlayer::Pause() { m_mpris->recording() ? m_mpris->recorder->pause(true) : p() ? p()->play(false) : void(); }
void MprisPlayer::Play() { m_mpris->recording() ? m_mpris->recorder->pause(false) : p() ? p()->play(true) : void(); }
void MprisPlayer::PlayPause() {
    if (m_mpris->recording())
        m_mpris->recorder->pause(m_mpris->recorder->state() != "paused");
    else if (p())
        p()->toggle();
}
void MprisPlayer::Stop() {
    if (m_mpris->recording())
        m_mpris->recorder->finish();
    else if (p())
        p()->play(false), p()->go(0);
}
void MprisPlayer::Seek(qlonglong by) { if (p() && !m_mpris->recording()) p()->jump(double(by) / 1e6); }
void MprisPlayer::SetPosition(const QDBusObjectPath& track, qlonglong at) {
    if (p() && !m_mpris->recording() && track == m_mpris->metadata()["mpris:trackid"].value<QDBusObjectPath>() && at >= 0 && double(at) / 1e6 <= p()->length())
        p()->go(double(at) / 1e6);
}
void MprisPlayer::OpenUri(const QString& uri) { if (p()) p()->load({uri}); }
