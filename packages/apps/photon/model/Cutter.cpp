#include "Cutter.hpp"
#include "Bake.hpp"
#include "Media.hpp"
#include "Player.hpp"

#include <QPainter>
#include <QSet>
#include <QUrl>
#include <algorithm>
#include <cmath>

namespace { constexpr int STEPS = 200; }

Cutter::Cutter(Player* player) : QObject(player), m_player(player) {}

bool Cutter::can() const { return !m_original.pieces.isEmpty(); }

void Cutter::forget() {
    m_film = m_original = m_saved = {};
    m_undo.clear(), m_redo.clear(), m_marks.clear(), m_asked.clear(), m_facts.clear();
    m_chosen = -1, m_cropping = m_held = false;
    m_saving.clear();
    emit chosenChanged();
    emit croppingChanged();
    emit savingChanged();
}
void Cutter::start(const QString& path, double length) {
    if (Media::isAddress(path) || length < Film::LEAST)
        return;
    if (!m_original.pieces.isEmpty() && m_original.pieces.first() == Piece{path, 0, length})
        return;
    m_original = m_film = Film::of(path, length);
    m_saved    = {};
    m_wants    = false;
    learn(path);
    emit changed();
}
void Cutter::learn(const QString& path, std::function<void(const Facts&)> then) {
    if (m_facts.contains(path) && m_facts[path].trouble.isEmpty())
        return then ? then(m_facts[path]) : void();
    Facts::ask(path, this, [this, path, then](const Facts& f) {
        if (m_original.pieces.isEmpty())
            return;
        m_facts[path] = f;
        if (then)
            then(f);
        m_wants ? prepare() : emit savingChanged();
    });
}

// ---- steps -----------------------------------------------------------------------------------------------------------------

bool Cutter::put(const Film& now, const QString& name) {
    if (now == m_film || m_original.pieces.isEmpty())
        return false;
    if (!m_held || !m_heldOne) {
        m_undo << Step{name, m_film};
        if (m_undo.size() > STEPS)
            m_undo.removeFirst();
    }
    m_heldOne = m_held;
    m_redo.clear();
    m_film = now;
    if (m_chosen >= m_film.pieces.size())
        m_chosen = -1, emit chosenChanged();
    m_saving.clear();
    emit changed();
    emit savingChanged();
    return true;
}
void Cutter::hold(bool on) { m_held = on, m_heldOne = false; }
void Cutter::undo() {
    if (m_undo.isEmpty())
        return;
    auto step = m_undo.takeLast();
    m_redo << Step{step.name, m_film};
    m_film = step.film;
    choose(m_chosen < m_film.pieces.size() ? m_chosen : -1);
    m_saving.clear();
    emit changed();
    emit savingChanged();
}
void Cutter::redo() {
    if (m_redo.isEmpty())
        return;
    auto step = m_redo.takeLast();
    m_undo << Step{step.name, m_film};
    m_film = step.film;
    choose(m_chosen < m_film.pieces.size() ? m_chosen : -1);
    m_saving.clear();
    emit changed();
    emit savingChanged();
}
void Cutter::revert() { put(m_original, "Revert"); }
void Cutter::choose(int piece) {
    if (piece == m_chosen)
        return;
    m_chosen = piece;
    emit chosenChanged();
}
void Cutter::setCropping(bool on) {
    if (on == m_cropping)
        return;
    m_cropping = on;
    emit croppingChanged();
    emit changed();                                            // the player shows all of the picture, or the part again
}

bool Cutter::split(double at) { auto f = m_film; return f.split(at) && put(f, "Split"); }
bool Cutter::remove(int piece) { auto f = m_film; return f.remove(piece) && put(f, "Delete Clip"); }
bool Cutter::removeRange(double from, double to) { auto f = m_film; return f.removeRange(from, to) && put(f, "Delete Part"); }
bool Cutter::keepRange(double from, double to) { auto f = m_film; return f.keepRange(from, to) && put(f, "Trim"); }
bool Cutter::move(int piece, int to) {
    auto f = m_film;
    if (!f.move(piece, to))
        return false;
    m_chosen = to;
    put(f, "Move Clip");
    emit chosenChanged();
    return true;
}
bool Cutter::trim(int piece, double from, double to) {
    if (piece < 0 || piece >= m_film.pieces.size())
        return false;
    const auto& source = m_film.pieces[piece].source;
    const double most  = source == m_original.pieces.first().source ? sourceLength() : m_facts.value(source).length;
    auto         f     = m_film;
    return f.trim(piece, from, to, most > 0 ? most : m_film.pieces[piece].to) && put(f, "Trim Clip");
}
void Cutter::append(const QStringList& files, int at) {
    if (!can())
        return emit said("Only a file on this computer can be edited.");
    auto place = std::make_shared<int>(at < 0 ? int(m_film.pieces.size()) : at);
    for (const auto& file : Player::known(files)) {
        if (Media::isAddress(file) || Media::isList(file))
            continue;
        learn(file, [this, file, place](const Facts& f) {
            if (!f.trouble.isEmpty() || f.length < Film::LEAST)
                return emit said(f.trouble.isEmpty() ? QStringLiteral("“%1” has no length.").arg(Media::name(file)) : f.trouble);
            auto film = m_film;
            if (film.insert(*place, {file, 0, f.length}))
                ++*place, put(film, "Add Clip");
        });
    }
}
bool Cutter::set(int piece, const QString& what, double value) {
    static const QHash<QString, QString> names{{"speed", "Speed"}, {"volume", "Volume"}, {"fadeIn", "Fade In"}, {"fadeOut", "Fade Out"}};
    auto                                 f = m_film;
    return names.contains(what) && f.set(piece, what, value) && put(f, names[what]);
}
void Cutter::muteRange(double from, double to) {
    auto f = m_film;
    f.split(from), f.split(to);
    for (int i = 0; i < f.pieces.size(); ++i)
        if (const double a = f.start(i), b = a + f.pieces[i].length(); a > from - Film::LEAST && b < to + Film::LEAST)
            f.set(i, "volume", 0);
    put(f, "Mute Part");
}
void Cutter::rotate(int by) { auto f = m_film; f.rotate(by), put(f, by < 0 ? "Rotate Left" : "Rotate Right"); }
void Cutter::flip(bool sideways) { auto f = m_film; f.flip(sideways), put(f, sideways ? "Flip Horizontal" : "Flip Vertical"); }
void Cutter::crop(double x, double y, double w, double h) {
    auto f = m_film;
    x = std::clamp(x, 0., 0.98), y = std::clamp(y, 0., 0.98);
    f.crop = {x, y, std::clamp(w, 0.02, 1 - x), std::clamp(h, 0.02, 1 - y)};
    if (std::abs(f.crop.x()) + std::abs(f.crop.y()) + std::abs(1 - f.crop.width()) + std::abs(1 - f.crop.height()) < 0.002)
        f.crop = {0, 0, 1, 1};
    put(f, "Crop");
}
void Cutter::silence(bool on) { auto f = m_film; f.silent = on, put(f, on ? "Remove Sound" : "Keep Sound"); }
void Cutter::replaceSound(const QString& given, double at) {
    const auto file = given.startsWith("file:") ? QUrl(given).toLocalFile() : given;
    if (file.isEmpty()) {
        auto f = m_film;
        f.soundAt = std::max(0., at);
        f.sound.clear(), put(f, "Own Sound");
        return;
    }
    learn(file, [this, file, at](const Facts& facts) {
        if (!facts.first("audio"))
            return emit said(QStringLiteral("There is no sound in “%1”.").arg(Media::name(file)));
        auto f = m_film;                                       // as it is now: it may have been cut meanwhile
        f.soundAt = std::max(0., at);
        f.sound = file, f.silent = false;
        put(f, "Replace Sound");
    });
}
int Cutter::addTitle(const QString& text, double from, double to) {
    auto f = m_film;
    f.titles << Title{text, std::max(0., from), std::min(to, f.length())};
    return put(f, "Add Title") ? int(f.titles.size()) - 1 : -1;
}
void Cutter::setTitle(int i, const QVariantMap& what) {
    auto m = m_film.toMap();
    auto l = m["titles"].toList();
    if (i < 0 || i >= l.size())
        return;
    auto one = l[i].toMap();
    one.insert(what);
    l[i] = one, m["titles"] = l;
    if (const auto f = Film::fromMap(m); f.titles.size() == m_film.titles.size())
        put(f, "Change Title");
}
void Cutter::removeTitle(int i) {
    auto f = m_film;
    if (i >= 0 && i < f.titles.size())
        f.titles.removeAt(i), put(f, "Delete Title");
}
int Cutter::addPatch(double from, double to) {
    auto f = m_film;
    f.patches << Patch{{0.35, 0.35, 0.3, 0.3}, std::max(0., from), std::min(to, f.length())};
    return put(f, "Blur a Part") ? int(f.patches.size()) - 1 : -1;
}
void Cutter::setPatch(int i, const QVariantMap& what) {
    auto m = m_film.toMap();
    auto l = m["patches"].toList();
    if (i < 0 || i >= l.size())
        return;
    auto one = l[i].toMap();
    one.insert(what);
    l[i] = one, m["patches"] = l;
    if (const auto f = Film::fromMap(m); f.patches.size() == m_film.patches.size())
        put(f, "Move Blur");
}
void Cutter::removePatch(int i) {
    auto f = m_film;
    if (i >= 0 && i < f.patches.size())
        f.patches.removeAt(i), put(f, "Delete Blur");
}

// ---- how it looks and sounds before it is saved ----------------------------------------------------------------------------

double Cutter::fadeAt(double at) const {
    const auto place = m_film.at(at);
    if (place.piece < 0 || !active())
        return 1;
    const auto&  p = m_film.pieces[place.piece];
    const double t = at - m_film.start(place.piece), left = p.length() - t;
    return std::clamp(std::min(p.fadeIn > 0 ? t / p.fadeIn : 1, p.fadeOut > 0 ? left / p.fadeOut : 1), 0., 1.);
}
double Cutter::gainAt(double at) const {
    const auto place = m_film.at(at);
    if (place.piece < 0)
        return 1;
    const double fade = fadeAt(at);
    return !m_film.sound.isEmpty() ? 1 : m_film.silent ? 0 : m_film.pieces[place.piece].volume * fade;
}
QImage Cutter::finished(QImage raw, double at) const {
    if (raw.isNull())
        return raw;
    const int turn = (m_facts.value(m_original.pieces.isEmpty() ? QString() : m_original.pieces.first().source).turn + m_film.turn) % 360;
    if (turn)
        raw = raw.transformed(QTransform().rotate(turn));
    if (m_film.mirror || m_film.upside)
        raw = raw.flipped((m_film.mirror ? Qt::Horizontal : Qt::Orientation(0)) | (m_film.upside ? Qt::Vertical : Qt::Orientation(0)));
    {
        QPainter p(&raw);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        for (const auto& b : m_film.patches)
            if (at >= b.from && at <= b.to) {
                const QRect r = QRectF(b.where.x() * raw.width(), b.where.y() * raw.height(), b.where.width() * raw.width(), b.where.height() * raw.height()).toAlignedRect() & raw.rect();
                p.drawImage(r, raw.copy(r).scaled(8, 8, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
            }
        for (const auto& t : m_film.titles)
            if (at >= t.from && at <= t.to)
                p.drawImage(0, 0, Bake::paint(t, raw.size()));
    }
    return m_film.cropped() ? raw.copy(QRectF(m_film.crop.x() * raw.width(), m_film.crop.y() * raw.height(), m_film.crop.width() * raw.width(), m_film.crop.height() * raw.height()).toAlignedRect()) : raw;
}

// ---- how it can be saved ---------------------------------------------------------------------------------------------------

double Cutter::lengthOf(const QString& source) const {
    const double known = m_facts.value(source).length, own = m_original.pieces.isEmpty() || m_original.pieces.first().source != source ? 0 : sourceLength();
    double       used  = 0;
    for (const auto& p : m_film.pieces)
        if (p.source == source)
            used = std::max(used, p.to);
    return std::max({own > 0 ? own : known, used});
}
void Cutter::prepare() {
    m_waits = 0;
    m_wants = !std::all_of(m_film.pieces.begin(), m_film.pieces.end(), [this](const Piece& p) { return m_facts.contains(p.source); });
    if (m_wants) {                                             // it goes on when they are known
        m_saving = {{"ready", false}};
        return emit savingChanged();
    }
    for (const auto& p : m_film.pieces)
        for (const double at : {p.from, p.to}) {
            const auto name = p.source + '\n' + QString::number(at, 'f', 2);
            if (m_asked.contains(name))
                continue;
            m_asked << name;
            ++m_waits;
            auto* tool = new Tool(this);
            connect(tool, &Tool::done, this, [this, tool, source = p.source](const QString&) {
                m_marks[source] = Facts::joined(m_marks[source] + Facts::marks(tool->said(), m_facts.value(source).begin));
                tool->deleteLater();
                if (--m_waits <= 0)
                    judge();
            });
            tool->start(Facts::marksNear(p.source, at, m_facts.value(p.source).begin));
        }
    if (!m_waits)
        judge();
    else {
        m_saving = {{"ready", false}};
        emit savingChanged();
    }
}
QHash<QString, QList<double>> Cutter::keys() const {
    QHash<QString, QList<double>> all;
    for (auto it = m_marks.begin(); it != m_marks.end(); ++it)
        for (const auto& m : it.value())
            if (m.key)
                all[it.key()] << m.pts;
    return all;
}
Cuts Cutter::cuts(const QString& to) const { return Bake::cuts(m_film, m_facts, m_marks, to); }
Film Cutter::onKeys() const { return Bake::onKeys(m_film, keys()); }
void Cutter::judge() {
    if (m_original.pieces.isEmpty())
        return;
    double     moved = 0;
    const auto near  = keys();
    const auto keyed = Bake::onKeys(m_film, near, &moved);
    const auto to    = Bake::container(m_original.pieces.first().source);
    auto       why   = Bake::whyExact(keyed, m_facts, to);
    // A cut that finds no key frame near would show rubbish until the next one.
    for (const auto& p : m_film.pieces)
        if (why.isEmpty() && p.from > 0.001 && near.value(p.source).isEmpty() && m_facts.value(p.source).first("video"))
            why = "no key frame was found near a cut";
    // A film as it was needs no cutting: it is copied as it is.
    const bool uncut = m_film.pieces.size() == 1 && m_film.pieces.first() == m_original.pieces.first();
    const auto sharp = uncut ? Cuts{.why = "nothing is cut"} : cuts(to);
    m_saving = {{"ready", true}, {"smart", sharp.why.isEmpty()}, {"again", sharp.again}, {"lossless", why.isEmpty()}, {"why", why}, {"moved", moved}, {"to", to}};
    emit savingChanged();
}
