#include "Photon.hpp"
#include "Places.hpp"
#include "Cutter.hpp"
#include "Media.hpp"

#include <QClipboard>
#include <QCryptographicHash>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMimeData>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <algorithm>

Photon::Photon(QObject* parent) : QObject(parent), m_queue(new Queue(this)), m_desktop(new Desktop(this)), m_recorder(new Recorder(m_queue, m_desktop, this)), m_eye(new Recorder(m_queue, nullptr, this)), m_chooser(new Chooser(this)), m_fetcher(new Fetcher(this)), m_mpris(new Mpris(m_recorder, this)) {
    connect(m_mpris, &Mpris::raise, this, &Photon::raiseWanted);
    connect(m_mpris, &Mpris::quit, this, &Photon::quitWanted);
}
Photon::~Photon() {
    qDeleteAll(findChildren<Player*>(Qt::FindDirectChildrenOnly)); // they write down where they are
    m_memory.save();
}

void Photon::setPrivate(bool on) {
    if (on == m_private)
        return;
    m_private = on;
    for (auto* p : findChildren<Player*>()) {
        if (on)                                                // up to here it may be remembered
            p->remember();
        p->isPrivate = on;
        emit p->fileChanged();
    }
    emit privateChanged();
    emit recentChanged();
}

Player* Photon::make() {
    auto* p      = new Player(&m_memory, this);
    p->isPrivate = m_private;
    connect(p, &Player::opened, this, [this, p] {
        p->remember();
        emit recentChanged();
        if (m_private || p->remote() || (!p->film() && !p->cover()))
            return;
        // A small picture for the island, in the memory of this session only.
        const auto run = Places::of(QStandardPaths::RuntimeLocation);
        if (run.isEmpty())
            return;
        m_fetcher->want(p->path(), p->film() ? std::min(60., p->length() * 0.1) : 0, 256, false, [p = QPointer<Player>(p), path = p->path(), run](const QImage& picture) {
            const auto file = run + "/dynos-photon-" + QString::fromLatin1(QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Md5).toHex()) + ".jpg";
            if (p && p->path() == path && !p->isPrivate && picture.save(file, "JPG", 85))
                p->setPicturePath(file);
            // That memory is RAM: an evening of songs must not fill it, one by one.
            const auto old = QDir(run).entryInfoList({"dynos-photon-*.jpg"}, QDir::Files, QDir::Time);
            for (qsizetype i = Memory::RECENT; i < old.size(); ++i)
                QFile::remove(old[i].filePath());
        });
    });
    // When the computer goes off nobody closes the window first: where one is gets written down at a pause, and once a minute.
    auto* minute = new QTimer(p);
    minute->setObjectName("minute");
    minute->setInterval(60'000);
    minute->setTimerType(Qt::VeryCoarseTimer);
    const auto note = [this, p] { p->remember(), m_memory.save(); };
    connect(minute, &QTimer::timeout, this, note);
    connect(p, &Player::playingChanged, this, [p, minute, note] {
        if (p->playing() == minute->isActive())
            return;
        p->playing() ? minute->start() : minute->stop();
        if (!p->playing())
            note();
    });
    return p;
}
void Photon::done(Player* p) {
    p->remember();
    if (m_mpris->player() == p) {
        const auto all  = findChildren<Player*>();
        const auto next = std::find_if(all.begin(), all.end(), [p](Player* o) { return o != p; });
        m_mpris->setPlayer(next == all.end() ? nullptr : *next);
    }
    p->close();
    p->deleteLater();
    keep();
}
void Photon::used(Player* p) { m_mpris->setPlayer(p); }
void Photon::keep() {
    if (!m_memory.save())
        emit said("What was played last could not be written down: there is no room on the disk.");
    emit recentChanged();
}
void Photon::clearRecent() { m_memory.clear(), keep(); }
void Photon::forget(const QString& path) { m_memory.forget(path), keep(); }

void Photon::findBars(Player* p) {
    if (!p->picture()["bars"].toList().isEmpty())
        return p->setPicture("bars", QVariantList());
    if (!p->film() || p->remote() || p->cutter()->active())
        return emit p->said(p->remote() ? "Only for files on this computer." : "Crop the picture instead: this film is being edited.");
    m_fetcher->bars(p->path(), p->length(), 0, [p = QPointer<Player>(p), path = p->path()](const QRectF& r) { // ffmpeg turns the pictures itself
        if (!p || p->path() != path)
            return;
        if (r.isEmpty())
            emit p->said("There are no black bars.");
        else
            p->setPicture("bars", QVariantList{r.x(), r.y(), r.width(), r.height()});
    });
}

// ---- what goes out ---------------------------------------------------------------------------------------------------------

Film Photon::filmOf(Player* p) const { return p->cutter()->film().pieces.isEmpty() ? Film::of(p->path(), p->length()) : p->cutter()->film(); }

// How a wish is fulfilled: what can be copied is copied, with exact cuts if possible.
Plan Photon::planOf(Player* p, const Wish& given, bool exact) const {
    const auto* cut  = p->cutter();
    auto        wish = given;
    wish.render      = wish.kind == "film" && !Tool::path("dynos-render").isEmpty();
    if (wish.codec != "copy")
        return Bake::plan(filmOf(p), cut->facts(), wish, m_queue->speed(Queue::kindOf(wish)));
    if (cut->saving()["smart"].toBool() && wish.kind == "film" && wish.words.isEmpty() && wish.to_ <= wish.from)
        if (const auto cuts = cut->cuts(wish.to); cuts.why.isEmpty())
            return Bake::smart(cuts, cut->facts(), [&] { auto whole = alike(p, wish.to); whole.render = wish.render; return whole; }(), m_queue->speed(Queue::kindOf(wish)));
    return Bake::plan(exact ? filmOf(p) : cut->onKeys(), cut->facts(), wish);
}
// As it was: the same kind of data, and good enough to be edited again.
Wish Photon::alike(Player* p, const QString& to) const {
    Wish        w;
    const auto  film = filmOf(p);
    const auto  facts = p->cutter()->facts().value(film.pieces.isEmpty() ? QString() : film.pieces.first().source);
    const auto* v = facts.first("video");
    w.to       = to;
    w.kind     = p->film() ? "film" : "sound";
    w.codec    = to == "webm" ? "vp9" : v && (v->codec == "hevc" || v->codec == "av1" || v->codec == "vp9") ? "hevc" : "h264";
    w.quality  = 85;
    w.hardware = m_queue->hardware().contains(w.codec) && facts.depth() == 8;
    return w;
}

QVariantMap Photon::plan(Player* p, const QVariantMap& given) const {
    if (!p || !p->open())
        return {{"ready", false}, {"trouble", "There is nothing to export."}};
    if (p->remote())
        return {{"ready", false}, {"trouble", "Only a file on this computer can be exported."}};
    const auto wish = Wish::fromMap(given);
    const auto film = filmOf(p);
    for (const auto& piece : film.pieces)
        if (!p->cutter()->facts().contains(piece.source))
            return {{"ready", false}, {"trouble", ""}};        // still being read
    const auto plan = planOf(p, wish);
    const auto size = Bake::sizeOf(film, p->cutter()->facts(), wish.high);
    return {{"ready", plan.trouble.isEmpty()}, {"trouble", plan.trouble}, {"how", plan.how}, {"bytes", plan.bytes}, {"seconds", plan.seconds}, {"wide", size.width()}, {"high", size.height()}};
}
QString Photon::exportTo(Player* p, const QVariantMap& given, const QString& target) {
    if (!p || !p->open())
        return "There is nothing to export.";
    const auto wish = Wish::fromMap(given);
    const auto plan = planOf(p, wish);
    if (!plan.trouble.isEmpty())
        return plan.trouble;
    const auto film = filmOf(p);
    for (const auto& piece : film.pieces)
        if (QFileInfo::exists(target) && QFileInfo(target).canonicalFilePath() == QFileInfo(piece.source).canonicalFilePath())
            return "This is the film itself. Choose another name.";
    if (wish.kind == "frames" && QFileInfo::exists(target))
        return "There is something of this name already.";
    m_queue->put(plan, target, QFileInfo(target).fileName(), Queue::kindOf(wish));
    return {};
}
QString Photon::save(Player* p, bool exact, const QString& target) {
    auto*      cut    = p->cutter();
    const auto source = cut->film().pieces.isEmpty() ? QString() : cut->film().pieces.first().source;
    if (source.isEmpty())
        return "There is nothing to save.";
    auto wish = alike(p, QFileInfo(target).suffix().toLower());
    if (!exact)
        wish.codec = "copy";
    const auto plan = planOf(p, wish);
    if (!plan.trouble.isEmpty())
        return plan.trouble;
    const bool same = QFileInfo::exists(target) && QFileInfo(target).canonicalFilePath() == QFileInfo(source).canonicalFilePath();
    m_queue->put(plan, target, QFileInfo(target).fileName(), Queue::kindOf(wish), [p = QPointer<Player>(p), same, path = p->path(), film = cut->film()](const QString& trouble) {
        if (!p || !trouble.isEmpty() || p->path() != path || p->cutter()->film() != film)
            return;
        p->cutter()->saved();
        if (same)
            p->pick(p->index(), false);                        // the file is another one now
    });
    return {};
}

QString Photon::proposal(Player* p, const QString& ending, const QString& note) const {
    const auto local  = p && !p->remote() && !p->path().isEmpty();
    auto       folder = local ? QFileInfo(p->path()).path() : Places::of(QStandardPaths::MoviesLocation);
    if (!QFileInfo(folder).isWritable())
        folder = Places::of(QStandardPaths::MoviesLocation);
    return Media::freeName(folder, Media::safeName(Media::name(p ? p->path() : QString()) + (note.isEmpty() ? QString() : ' ' + note)), ending);
}
QString Photon::savePicture(Player* p, const QString& given) {
    const auto picture = p->still();
    if (picture.isNull())
        return {};
    const auto pictures = Places::of(QStandardPaths::PicturesLocation);
    QDir().mkpath(pictures);
    const auto target = given.isEmpty() ? Media::freeName(pictures, Media::safeName(QStringLiteral("%1 at %2").arg(Media::name(p->path()), Media::clock(p->at()).replace(':', '.'))), "png") : given;
    const auto half   = target + ".part";
    if (!picture.save(half, QFileInfo(target).suffix().toLower() == "jpg" ? "JPG" : "PNG", 95)) {
        QFile::remove(half);
        return {};
    }
    QFile::remove(target);
    return QFile::rename(half, target) ? target : QString();
}
bool Photon::copyPicture(Player* p) {
    const auto picture = p->still();
    if (!picture.isNull())
        QGuiApplication::clipboard()->setImage(picture);
    return !picture.isNull();
}
void Photon::copyFile(const QString& path) {
    auto* data = new QMimeData;
    data->setUrls({QUrl::fromLocalFile(path)});
    data->setText(path);
    data->setData("x-special/gnome-copied-files", "copy\n" + QUrl::fromLocalFile(path).toEncoded());
    QGuiApplication::clipboard()->setMimeData(data);
}
void Photon::show(const QString& path) {
    auto call = QDBusMessage::createMethodCall("org.freedesktop.FileManager1", "/org/freedesktop/FileManager1", "org.freedesktop.FileManager1", "ShowItems");
    call << QStringList{QString::fromLatin1(QUrl::fromLocalFile(path).toEncoded())} << QString();
    QDBusConnection::sessionBus().send(call);
}

QStringList Photon::beside(const QString& path) {
    if (Media::isAddress(path) || !QFileInfo(path).isFile())
        return {path};
    auto       all  = Media::in(QFileInfo(path).path());
    const bool song = Media::isSound(path);                    // songs belong to songs, films to films
    all.removeIf([&](const QString& f) { return Media::isSound(f) != song; });
    return all.contains(path) ? all : QStringList{path};
}
QString Photon::clock(double seconds, int digits) { return Media::clock(seconds, digits); }
QString Photon::size(double bytes) { return Media::size(bytes); }
QString Photon::url(const QString& path) { return Media::isAddress(path) ? path : QString::fromLatin1(QUrl::fromLocalFile(path).toEncoded()); }
QString Photon::local(const QString& url) { return url.startsWith("file:") ? QUrl(url).toLocalFile() : url; }
QString Photon::wrongAddress(const QString& text) { return Media::wrongAddress(text); }
QString Photon::name(const QString& path) { return Media::name(path); }
