// Folio: from files and into files.
#include "Folio.hpp"
#include "core/Develop.hpp"
#include "core/Draw.hpp"
#include "core/Exif.hpp"
#include "core/Lossless.hpp"

#include <QRegularExpression>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QPainter>
#include <QTimer>
#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;
namespace {
    constexpr int SEALED = 300;                                // dots to an inch of a page that was redacted
    QString sized(qint64 bytes) { return QLocale::c().formattedDataSize(bytes, 1, QLocale::DataSizeSIFormat); }
    QString pageSize(const QSizeF& s) {
        const auto mm = s / 72 * 25.4;
        static const std::pair<const char*, QSizeF> known[] = {{"A3", {297, 420}}, {"A4", {210, 297}}, {"A5", {148, 210}}, {"A6", {105, 148}}, {"Letter", {215.9, 279.4}}, {"Legal", {215.9, 355.6}}, {"B5", {176, 250}}};
        for (const auto& [name, k] : known)
            for (const bool lies : {false, true})
                if (const auto t = lies ? k.transposed() : k; std::abs(t.width() - mm.width()) < 1.5 && std::abs(t.height() - mm.height()) < 1.5)
                    return QStringLiteral("%1 × %2 mm (%3)").arg(std::lround(mm.width())).arg(std::lround(mm.height())).arg(QLatin1String(name));
        return QStringLiteral("%1 × %2 mm").arg(std::lround(mm.width())).arg(std::lround(mm.height()));
    }
    // How large a picture is on paper: as its file says, or so that its longer side fills an A4 page.
    double dotsOf(const Leaf& l) { return l.source->info.dpi >= 30 ? l.source->info.dpi : std::max(l.size.width(), l.size.height()) / 842 * 72; }
}

Loaded Folio::load(const QString& path, const QByteArray& password, const Originals* originals, const Work::Watch* watch) {
    Loaded out;
    out.path = path;
    try {
        const QFileInfo info(path);
        if (!info.exists())
            throw Trouble("The file no longer exists.");
        if (info.isDir())
            throw Trouble("This is a folder.");
        if (info.size() == 0)
            throw Trouble("The file is empty.");
        auto s   = std::make_shared<Source>();
        s->path  = info.absoluteFilePath();
        s->name  = info.fileName();
        s->stamp = Safe::stamp(path);
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly))
            throw Trouble("You don’t have permission to open this file.");
        const auto first = f.read(4096);
        f.close();
        out.source = s;
        if (first.contains("%PDF-")) {
            out.kind = "pdf";
            const auto  b = Safe::read(path, 2LL << 30);
            Pdf::Answer a;
            s->password = password;
            s->pdf      = Pdf::open(b, password, &a);
            if (a == Pdf::NeedsPassword || a == Pdf::WrongPassword) {
                out.need = a == Pdf::NeedsPassword ? Loaded::Password : Loaded::WrongPassword;
                return out;
            }
            if (!s->pdf)
                throw Trouble("The PDF is damaged and can’t be opened.");
            if (watch) watch->check();
            s->notes = Binder::notes(b, password, watch ? watch->stop() : nullptr);
            for (int i = 0; i < s->pdf->pages(); ++i) out.leaves << leafOf(s, i);
            return out;
        }
        out.kind = "pictures";
        s->info  = Picture::look(path);
        if (s->info.format.isEmpty())
            throw Trouble("Prism can’t open this type of file.");
        if (!s->info.size.isValid()) {                         // some formats tell their size only when they are read
            const auto i = Picture::read(s->bytes(), s->name);
            if (i.isNull()) throw Trouble("The image is damaged and can’t be opened.");
            s->info.size = i.size();
        }
        auto l = leafOf(s, -1);
        if (originals)
            if (const auto k = originals->of(path); k && k->stamp == s->stamp && !k->original.isEmpty()) {
                s->hold(k->original);                          // it goes on where it was left
                l.recipe = k->recipe;
                l.marks  = k->marks;
                s->info  = Picture::look(k->original, s->name);
            }
        out.leaves << l;
    } catch (const Trouble& t) {
        out.trouble = t.text;
    }
    return out;
}
Loaded Folio::picture(const QImage& image, const QString& name) {
    Loaded out;
    auto   s = std::make_shared<Source>();
    s->name  = name;
    s->hold(Picture::write(image, "png", 100));
    s->info  = Picture::look(s->bytes(), name);
    out.kind   = "pictures";
    out.source = s;
    out.leaves << leafOf(s, -1);
    return out;
}
Loaded Folio::paged(const QByteArray& pdf, const QString& name) {
    Loaded out;
    auto   s = std::make_shared<Source>();
    s->name  = name;
    s->pdf   = Pdf::open(pdf, {}, nullptr);
    out.kind = "pdf";
    if (!s->pdf) {
        out.trouble = "The PDF could not be read.";
        return out;
    }
    s->notes   = Binder::notes(pdf, {});
    out.source = s;
    for (int i = 0; i < s->pdf->pages(); ++i) out.leaves << leafOf(s, i);
    return out;
}
Loaded Folio::blank(const QSizeF& points, int pages) {
    Binder::Order o;
    Binder::Sheet s;
    s.size = points;
    for (int i = 0; i < std::max(1, pages); ++i) o.sheets << s;
    return paged(Binder::write(o), "Untitled.pdf");
}

void Folio::insertFiles(int at, const QVariantList& urls) {
    QStringList paths;
    for (const auto& u : urls) if (const auto p = u.toUrl().toLocalFile(); !p.isEmpty()) paths << p;
    if (paths.isEmpty())
        return;
    const bool   ours = pictures();
    const QSizeF page = count() ? m_now.leaves[std::clamp(at - 1, 0, count() - 1)].seen() : QSizeF(595, 842);
    const auto   originals = m_originals;
    m_work.start("Inserting", [=](Work::Watch& w) {
        QList<Loaded> all;
        for (const auto& p : paths) {
            w.check();
            auto l = load(p, {}, originals.get(), &w);
            if (!l.trouble.isEmpty()) throw Trouble(QFileInfo(p).fileName() + ": " + l.trouble);
            if (l.need != Loaded::Nothing) throw Trouble(QFileInfo(p).fileName() + " is password-protected and can’t be inserted.");
            if (ours && l.kind == "pdf") throw Trouble("PDF pages cannot be added to images.");
            if (!ours && l.kind == "pictures") {               // a page of its own, no larger than its neighbour
                const auto& leaf = l.leaves[0];
                const auto  i    = Press::the().picture(leaf, w.stop());
                Binder::Order o;
                Binder::Sheet s;
                s.size = QSizeF(i.size()) / dotsOf(leaf) * 72;
                if (s.size.width() > page.width() || s.size.height() > page.height()) s.size.scale(page, Qt::KeepAspectRatio);
                s.image = i;
                if (l.source->info.plain && leaf.recipe.empty()) s.jpeg = l.source->bytes();
                o.sheets << s;
                l = paged(Binder::write(o), l.source->name);
            }
            all << l;
        }
        return QVariant::fromValue(all);
    }, [=, this](const QVariant& v) { insert(at, v.value<QList<Loaded>>(), ours ? "Add Images" : "Insert Pages"); }, [this](const QString& t) { if (!t.isEmpty()) emit said("The file could not be inserted.", t); });
}

// ---- out ---------------------------------------------------------------------------------------------------------------------------------
Binder::Order Folio::bound(const State& state, const QList<int>& which, bool flat, const Work::Watch& watch) {
    Binder::Order  o;
    QList<Source*> known;
    const auto     number = [&](const SourcePtr& s) {
        if (const auto i = known.indexOf(s.get()); i >= 0) return int(i);
        known << s.get();
        const auto b = s->pdf->filled();
        if (b.isEmpty()) throw Trouble("The form could not be written.");
        o.sources << Binder::Source{b, s->password};
        return int(known.size()) - 1;
    };
    for (const int i : which)                                  // the file that is saved comes first, for all that is not on its pages
        if (state.main && state.leaves[i].source == state.main) { number(state.main); break; }
    auto shown = std::make_shared<QList<Leaf>>();
    const int all = int(state.leaves.size());
    for (qsizetype n = 0; n < which.size(); ++n) {
        watch.check();
        const auto&   l = state.leaves[which[n]];
        Binder::Sheet s;
        QList<Mark>   marks = l.marks;
        const auto    prints = state.prints.any() ? state.prints.on(l.seen(), which[n], all) : QList<Mark>();
        if (l.picture()) {
            const double k = 72 / dotsOf(l);
            const auto   to = QTransform::fromScale(k, k);
            const auto   i  = Press::the().picture(l, watch.stop());
            if (i.isNull()) throw Trouble("The image could not be read.");
            s.size  = l.size * k;
            s.image = i;
            if (l.source->info.plain && l.recipe.empty()) s.jpeg = l.source->bytes();
            if (l.forget && !s.jpeg.isEmpty()) s.jpeg = Exif::without(s.jpeg, l.forget == 1);
            if (l.has(Mark::Redact)) {                         // burnt into the pixels, and nothing is left below
                Press::Order p;
                p.leaf = l;
                p.file = true;
                s.image = Press::the().sheet(p, watch.stop());
                s.jpeg.clear();
                marks.clear();
            }
            for (auto& m : marks) s.burnt << m.mapped(to);
            s.words = l.read ? std::make_shared<const Words>(l.read->moved(to)) : nullptr;
            auto page = l;                                     // for a loupe
            shown->append(page);
            o.sheets << s;
            continue;
        }
        s.source = l.source ? number(l.source) : -1;
        s.page   = l.page;
        s.size   = l.size;
        s.turn   = l.turn;
        s.crop   = l.crop;
        s.gone   = l.gone;
        s.words  = l.read;
        QList<QRectF> seals;
        for (const auto& m : marks) if (m.kind == Mark::Redact) seals << m.box.normalized();
        marks.removeIf([](const Mark& m) { return m.kind == Mark::Redact; });
        if (!seals.isEmpty()) {
            // The page becomes a picture of itself with black in it: what was drawn there is not covered but gone, words, lines and pictures alike.
            Leaf bare  = l;
            bare.marks.clear();
            for (const auto& m : marks)                        // a mark that touches a black place becomes part of the picture too
                if (std::any_of(seals.begin(), seals.end(), [&](const QRectF& r) { return r.intersects(m.painted()); })) bare.marks << m;
            marks.removeIf([&](const Mark& m) { return bare.mark(m.id) != nullptr; });
            bare.turn = 0;
            bare.crop = {};
            Press::Order p;
            p.leaf  = bare;
            p.scale = std::min(SEALED / 72., 9000 / std::max(l.size.width(), l.size.height()));
            p.file  = true;
            auto image = Press::the().sheet(p, watch.stop());
            watch.check();
            if (image.isNull()) throw Trouble("The page could not be drawn.");
            {
                QPainter q(&image);
                for (const auto& r : seals) q.fillRect(QRectF(r.topLeft() * p.scale, r.size() * p.scale).toAlignedRect(), Qt::black);
            }
            s.sealed = true;
            s.seals  = seals;
            s.image  = image;
            const auto w = wordsOf(l);
            s.words  = w ? std::make_shared<const Words>(w->without(seals)) : nullptr;
        }
        const auto back = l.shown().inverted();
        if (flat) s.burnt = marks;
        else s.marks = marks;
        for (const auto& m : prints) s.burnt << m.mapped(back);
        shown->append(l);
        o.sheets << s;
    }
    o.below = [shown](int sheet, const QRectF& area, double scale) {
        const auto& l = (*shown)[sheet];
        if (!l.picture())
            return Press::the().below(l, area, scale);
        const double k = 72 / dotsOf(l);
        return Press::the().below(l, QRectF(area.topLeft() / k, area.size() / k), scale * k);
    };
    o.tells    = state.tells;
    o.forgets  = state.forgets;
    o.title    = state.title;
    o.author   = state.author;
    o.subject  = state.subject;
    o.keywords = state.keywords;
    o.locking  = decltype(o.locking)(state.locking);
    o.lock     = state.lock;
    return o;
}

QByteArray Folio::written(const State& state, const QList<int>& which, const QVariantMap& how, Work::Watch& watch) {
    auto o = bound(state, which, how["flat"].toBool(), watch);
    if (how["squeeze"].toBool()) {
        o.squeeze = true;
        o.dpi     = std::clamp(how.value("dpi", 150).toInt(), 30, 1200);
        o.quality = std::clamp(how.value("quality", 70).toInt(), 10, 100);
    }
    if (how["clean"].toBool()) {
        o.forgets = true;
        o.tells   = false;
    }
    if (how.contains("password") && !how["password"].toString().isEmpty()) {
        o.locking = Binder::Order::Set;
        o.lock    = {true, how["password"].toString(), {}, true, true, true};
    }
    return Binder::write(o, watch.tell(), watch.stop());
}

QImage Folio::drawn(const Leaf& l, int index, const State& state, double scale, const Work::Watch& watch) {
    Press::Order p;
    p.leaf  = l;
    p.scale = scale;
    p.file  = true;
    if (state.prints.any()) p.prints = state.prints.on(l.seen(), index, int(state.leaves.size()));
    const auto i = Press::the().sheet(p, watch.stop());
    watch.check();
    if (i.isNull()) throw Trouble("The image could not be drawn.");
    return i;
}
// Turns, mirrors and upright crops of a JPEG go into the file without unpacking it. Empty: something else was done to it.
QByteArray Folio::turnedOnly(const Leaf& l, const State& state, const QByteArray& original) {
    if (l.source->info.format != "jpeg" || !l.marks.isEmpty() || state.prints.any() || l.recipe.empty()) return {};
    return Lossless::saved(original, l.recipe, l.forget == 0, l.forget < 2);
}
QByteArray Folio::coded(const Leaf& l, int index, const State& state, const QVariantMap& how, const Work::Watch& watch, QSize* size) {
    const auto format  = how.value("format", "png").toString();
    const int  quality = how.value("quality", 90).toInt();
    double     scale   = l.picture() ? 1 : std::clamp(how.value("dpi", 150).toDouble(), 20., 1200.) / 72;
    if (const double wide = how["width"].toDouble(); wide > 0) scale = wide / l.seen().width();
    if (const double most = how["longest"].toDouble(); most > 0) scale = std::min(scale, most / std::max(l.seen().width(), l.seen().height()));
    // Large ones are made at full size and then smaller, so that a mark is as thick as it was.
    auto image = l.picture() && scale < 1 ? Develop::scaled(drawn(l, index, state, 1, watch), (l.seen() * scale).toSize().expandedTo({1, 1}), watch.stop()) : drawn(l, index, state, scale, watch);
    watch.check();
    if (!l.picture()) {
        image.setDotsPerMeterX(int(std::lround(scale * 72 / 0.0254)));
        image.setDotsPerMeterY(image.dotsPerMeterX());
    }
    QByteArray exif;
    if (l.picture() && l.forget < 2 && !how["clean"].toBool() && (format == "jpeg" || format == "png" || format == "webp"))
        try { exif = Exif::clean(Exif::block(l.source->bytes()), l.forget == 0); } catch (const Trouble&) {}
    if (size) *size = image.size();
    if (image.sizeInBytes() > 160'000'000) Press::the().rest(); // the original is not needed any more: two of this size are enough
    const auto b = Picture::write(image, format, quality, exif);
    if (b.isEmpty()) throw Trouble("This image can’t be saved as " + format.toUpper() + '.');
    return b;
}

bool Folio::canSave() const {
    if (!pictures())
        return !m_path.isEmpty();
    for (const auto& l : m_now.leaves)
        if (m_savedRevs.value(l.id) != l.rev) {
            const auto all = Picture::formats();
            if (l.source->path.isEmpty() || l.source->info.moving || std::none_of(all.begin(), all.end(), [&](const Picture::Format& f) { return f.id == l.source->info.format && f.id != "ico"; }))
                return false;
        }
    return true;
}
void Folio::save() {
    if (!dirty() || !canSave())
        return;
    if (!pictures())
        return saveAs(QUrl::fromLocalFile(m_path));
    struct Job { Leaf leaf; int index; };
    QList<Job> jobs;
    for (int i = 0; i < count(); ++i)
        if (const auto& l = m_now.leaves[i]; m_savedRevs.value(l.id) != l.rev) jobs << Job{l, i};
    const auto state = m_now;
    m_work.start("Saving", [=, originals = m_originals](Work::Watch& w) {
        QVariantHash done;
        for (qsizetype n = 0; n < jobs.size(); ++n) {
            w.done = double(n) / double(jobs.size());
            w.check();
            const auto& l        = jobs[n].leaf;
            const auto  original = l.source->bytes();
            QByteArray  b;
            // Only what a camera wrote is to go: then not one pixel changes.
            if (l.recipe.empty() && l.marks.isEmpty() && l.forget) b = Exif::without(original, l.forget == 1);
            if (b.isEmpty()) b = turnedOnly(l, state, original);
            if (b.isEmpty()) b = coded(l, jobs[n].index, state, {{"format", l.source->info.format}, {"quality", 93}}, w, nullptr);
            l.source->hold(original);
            const bool other = originals && !originals->goesOn(l.source->path);
            Safe::write(l.source->path, b);
            l.source->stamp = Safe::stamp(l.source->path);
            if (other) originals->forget(l.source->path);      // steps of this picture must never lie upon another one
            if (originals) l.has(Mark::Redact) || l.forget ? originals->forget(l.source->path) : originals->keep(l.source->path, original, l.recipe, l.marks);
            done[QString::number(l.id)] = double(l.rev);
        }
        return QVariant(done);
    }, [this](const QVariant& v) {
        const auto h = v.toHash();
        for (auto it = h.begin(); it != h.end(); ++it) m_savedRevs[it.key().toULongLong()] = quint64(it.value().toDouble());
        ++m_version;
        if (count()) emit dataChanged(index(0), index(count() - 1), {DirtyRole});
        emit changed();
        emit saved(path());
    }, [this](const QString& t) { if (!t.isEmpty()) emit said("The file could not be saved.", t + " The existing file was not changed."); });
}

void Folio::saveAs(const QUrl& to) {
    const auto path = to.toLocalFile();
    if (path.isEmpty() || !count())                            // the last picture may have been removed
        return;
    const auto state = m_now;
    if (pictures()) {
        const auto leaf   = m_current < count() ? m_now.leaves[m_current] : Leaf();
        const auto ending = QFileInfo(path).suffix().toLower();
        const auto all    = Picture::formats();
        const auto f      = std::find_if(all.begin(), all.end(), [&](const Picture::Format& k) { return k.ending == ending || k.id == ending || (k.id == "jpeg" && ending == "jpeg") || (k.id == "tiff" && ending == "tif"); });
        if (f == all.end())
            return emit said(u"Images can’t be saved as “%1” here."_s.arg(ending), {});
        const int i = m_current;
        m_work.start("Saving", [=](Work::Watch& w) {
            const auto original = leaf.source->bytes();
            auto       b        = f->id == "jpeg" ? turnedOnly(leaf, state, original) : QByteArray();
            if (b.isEmpty()) b = coded(leaf, i, state, {{"format", f->id}, {"quality", 93}}, w, nullptr);
            leaf.source->hold(original);
            Safe::write(path, b);
            return QVariant(double(leaf.rev));
        }, [=, this](const QVariant& v) {
            leaf.source->path        = path;
            leaf.source->name        = QFileInfo(path).fileName();
            leaf.source->stamp       = Safe::stamp(path);
            leaf.source->info.format = f->id;
            m_savedRevs[leaf.id]     = quint64(v.toDouble());
            ++m_version;
            emit dataChanged(index(0), index(count() - 1));
            emit changed();
            emit saved(path);
        }, [this](const QString& t) { if (!t.isEmpty()) emit said("The file could not be saved.", t); });
        return;
    }
    QList<int> all;
    for (int i = 0; i < count(); ++i) all << i;
    const bool seals = hasSeals(), over = QFileInfo::exists(path) && QFileInfo(path) == QFileInfo(m_path);
    m_work.start("Saving", [=, originals = m_originals, main = m_main](Work::Watch& w) {
        const auto b = written(state, all, {}, w);
        // Read back before it takes the old one's place: a file that cannot be opened must never replace one that can.
        Pdf::Answer a;
        const auto  password = state.locking == Binder::Order::Set ? state.lock.open.toUtf8() : state.locking == Binder::Order::Remove ? QByteArray() : main && main->pdf ? main->password : QByteArray();
        const auto  check    = Pdf::open(b, password, &a);
        if (!check || check->pages() != all.size()) throw Trouble("The saved file could not be verified.");
        const auto before = over && !seals && main && main->pdf ? main->pdf->bytes() : QByteArray();
        const bool other = over && originals && !originals->goesOn(path);
        Safe::write(path, b);
        if (originals) {
            if (seals || state.forgets || other) originals->forget(path);
            if (!seals && !state.forgets && !before.isEmpty()) originals->keep(path, before);
        }
        return QVariant(password);
    }, [=, this](const QVariant& v) {
        m_path = path;
        if (seals) {                                           // what is gone from the file goes from here too, with the whole past
            auto again = load(path, v.toByteArray(), nullptr);
            if (again.trouble.isEmpty() && again.need == Loaded::Nothing)
                replace({again});
            else
                m_savedVersion = state.version;
        } else {
            m_savedVersion = state.version;
            if (m_main) {
                m_main->path  = path;
                m_main->name  = QFileInfo(path).fileName();
                m_main->stamp = Safe::stamp(path);
            }
        }
        ++m_version;
        emit changed();
        emit saved(path);
    }, [this](const QString& t) { if (!t.isEmpty()) emit said("The file could not be saved.", t + " The existing file was not changed."); });
}

void Folio::exportTo(const QUrl& to, const QVariantMap& how) {
    const auto path   = to.toLocalFile();
    const auto format = how["format"].toString();
    auto       which  = rows(how["leaves"].toList());
    if (path.isEmpty() || !count())
        return;
    if (which.isEmpty())
        for (int i = 0; i < count(); ++i) which << i;
    const auto state = m_now;
    const auto name  = QFileInfo(title()).completeBaseName();
    m_work.start("Exporting", [=](Work::Watch& w) {
        QStringList out;
        if (format == "pdf") {
            Safe::write(path, written(state, which, how, w));
            return QVariant(QStringList{path});
        }
        const QFileInfo at(path);
        const auto      all = Picture::formats();
        const auto      f   = std::find_if(all.begin(), all.end(), [&](const Picture::Format& k) { return k.id == format; });
        const auto      end = '.' + (f == all.end() ? format : f->ending);
        const int       digits = int(QString::number(state.leaves.size()).size());
        for (qsizetype n = 0; n < which.size(); ++n) {
            w.done = double(n) / double(which.size());
            w.check();
            const auto& l = state.leaves[which[n]];
            const auto  b = coded(l, which[n], state, how, w, nullptr);
            // One goes where it was said to; many go beside it, each under its own name or with its number.
            QString     p = path;
            if (which.size() > 1 || at.isDir())
                p = Safe::free((at.isDir() ? path : at.path()) + '/' + (l.picture() ? QFileInfo(l.source->name).completeBaseName() : (at.isDir() ? name : at.completeBaseName()) + ' ' + QString::number(which[n] + 1).rightJustified(digits, '0')) + end);
            Safe::write(p, b);
            out << p;
        }
        return QVariant(out);
    }, [this](const QVariant& v) { emit exported(v.toStringList()); }, [this](const QString& t) { if (!t.isEmpty()) emit said("The document could not be exported.", t); });
}

void Folio::split(const QUrl& folder, const QVariantList& parts) {
    const auto path = folder.toLocalFile();
    if (path.isEmpty() || pictures() || parts.isEmpty())
        return;
    const auto state = m_now;
    m_work.start("Splitting", [=](Work::Watch& w) {
        QStringList out;
        for (qsizetype n = 0; n < parts.size(); ++n) {
            const auto part = parts[n].toMap();
            QList<int> which;
            for (int i = std::max(0, part["from"].toInt()); i <= std::min<int>(part["to"].toInt(), int(state.leaves.size()) - 1); ++i) which << i;
            if (which.isEmpty()) continue;
            w.check();
            Work::Watch own;                                   // how far this part is does not count for the whole
            const auto  pdf = written(state, which, {}, own);
            auto        name = part["name"].toString().simplified();
            name.remove(QRegularExpression("[/\\x00-\\x1f]")); // a title of a chapter may hold anything
            if (name.isEmpty() || name.startsWith('.')) name = "Part " + QString::number(n + 1);
            const auto p = Safe::free(path + '/' + name.left(120) + ".pdf");
            Safe::write(p, pdf);
            out << p;
            w.done = double(n + 1) / double(parts.size());
        }
        return QVariant(out);
    }, [this](const QVariant& v) { emit exported(v.toStringList()); }, [this](const QString& t) { if (!t.isEmpty()) emit said("The document could not be split.", t); });
}

void Folio::estimate(const QVariantMap& how) {
    if (m_sizer.running()) {                                   // the last question is the one that counts
        m_nextSize = how;
        m_sizer.stop();
        return;
    }
    m_nextSize.clear();
    if (!count())
        return;
    const auto state = m_now;
    auto       which = rows(how["leaves"].toList());
    if (which.isEmpty())
        for (int i = 0; i < count(); ++i) which << i;
    const auto next = [this] { if (!m_nextSize.isEmpty()) estimate(std::exchange(m_nextSize, {})); };
    m_sizer.start({}, [=](Work::Watch& w) {
        QSize size;
        if (how["format"].toString() == "pdf")
            return QVariant(QVariantList{double(written(state, which, how, w).size()), QSizeF()});
        const auto b = coded(state.leaves[which[0]], which[0], state, how, w, &size);
        return QVariant(QVariantList{double(b.size()), QSizeF(size)});
    }, [=, this](const QVariant& v) {
        if (m_nextSize.isEmpty()) emit estimated(v.toList()[0].toDouble(), v.toList()[1].toSizeF(), {});
        next();
    }, [=, this](const QString& t) {
        if (!t.isEmpty() && m_nextSize.isEmpty()) emit estimated(0, {}, t);
        next();
    });
}

bool Folio::hasOriginal() const { return m_originals && !path().isEmpty() && m_originals->has(path()); }
void Folio::toOriginal() {
    const auto k = m_originals ? m_originals->of(path()) : std::nullopt;
    if (!k || k->original.isEmpty())
        return;
    if (pictures()) {
        const int i = m_current;
        change("Revert to Original", [&](State& s) {
            auto& l   = s.leaves[i];
            auto  was = std::make_shared<Source>();            // a source of its own: the steps before belong to the other one
            was->path  = l.source->path;
            was->name  = l.source->name;
            was->stamp = l.source->stamp;
            was->info  = Picture::look(k->original, was->name);
            was->hold(k->original);
            l.source = was;
            l.recipe = {};
            l.marks.clear();
            l.forget = 0;
            l.size   = was->info.size;
            l.rev    = fresh();
        });
        return;
    }
    // A PDF goes back at once, in its file too; the one that was there is the original's successor no more.
    try {
        const auto word = m_main ? m_main->password : QByteArray();
        if (Pdf::Answer a; !Pdf::open(k->original, word, &a) && (a == Pdf::NeedsPassword || a == Pdf::WrongPassword)) // it was taken off since, and nobody knows it here
            throw Trouble("The original is protected with a password that this document no longer has. The existing file was not changed.");
        Safe::write(m_path, k->original);
        m_originals->forget(m_path);
        auto again = load(m_path, word, nullptr);
        if (!again.trouble.isEmpty()) throw Trouble(again.trouble);
        replace({again});
        emit saved(m_path);
    } catch (const Trouble& t) {
        emit said("The document could not be reverted.", t.text);
    }
}
void Folio::watch(bool on) {
    if (!on || path().isEmpty()) {
        m_eye.reset();
        return;
    }
    const auto        at = path();
    const QStringList want{at, QFileInfo(at).path()};          // the folder too: many programs put a new file in the place of the old one
    if (!m_eye) {
        m_eye = std::make_unique<QFileSystemWatcher>();
        auto* rest = new QTimer(m_eye.get());                  // until it is written to its end
        rest->setSingleShot(true);
        rest->setInterval(250);
        connect(rest, &QTimer::timeout, this, [this] { watch(true); emit stirred(); });
        connect(m_eye.get(), &QFileSystemWatcher::fileChanged, rest, qOverload<>(&QTimer::start));
        connect(m_eye.get(), &QFileSystemWatcher::directoryChanged, rest, qOverload<>(&QTimer::start));
    }
    for (const auto& old : m_eye->files() + m_eye->directories()) if (!want.contains(old)) m_eye->removePath(old);
    for (const auto& now : want) if (!m_eye->files().contains(now) && !m_eye->directories().contains(now) && QFileInfo::exists(now)) m_eye->addPath(now);
}
QString Folio::look() {
    if (m_work.running())
        return {};
    for (const auto& s : pictures() ? QList<SourcePtr>{m_current < count() ? m_now.leaves[m_current].source : nullptr} : QList<SourcePtr>{m_main})
        if (s && !s->path.isEmpty()) {
            const auto now = Safe::stamp(s->path);
            if (now.size < 0) return "gone";
            if (!(now == s->stamp)) return "changed";
        }
    return {};
}
void Folio::reload() {
    if (pictures()) {
        if (m_current >= count()) return;
        const auto l = load(path(), {}, m_originals.get());
        if (!l.trouble.isEmpty()) return emit said("The file could not be reloaded.", l.trouble);
        const int i = m_current;
        change("Reload", [&](State& s) { auto n = l.leaves[0]; n.id = s.leaves[i].id; n.rev = fresh(); for (auto& m : n.marks) m.id = nextMark(); s.leaves[i] = n; });
        m_savedRevs[m_now.leaves[i].id] = m_now.leaves[i].rev;
        emit changed();
        return;
    }
    const auto l = load(m_path, m_main ? m_main->password : QByteArray(), nullptr);
    if (!l.trouble.isEmpty() || l.need != Loaded::Nothing) {
        if (m_main) m_main->stamp = Safe::stamp(m_path);
        return emit said("The file could not be reloaded.", l.trouble);
    }
    replace({l});
}

// ---- what there is to know --------------------------------------------------------------------------------------------------------------------
void Folio::inspect(double id) {
    const auto* found = leaf(quint64(id));
    if (!found)
        return;
    if (m_inspector.running()) {
        m_nextInspected = id;
        m_inspector.stop();
        return;
    }
    m_nextInspected = 0;
    const auto l     = *found;
    const auto state = m_now;
    const auto file  = path();
    const int  n     = count();
    const auto next  = [this] { if (m_nextInspected != 0) inspect(m_nextInspected); };
    m_inspector.start({}, [=](Work::Watch& w) {
        QVariantList all;
        const auto   say = [&](const QString& group, const QString& name, const QString& value) { if (!value.isEmpty()) all << QVariantMap{{"group", group}, {"name", name}, {"value", value}}; };
        const QFileInfo f(l.picture() ? l.source->path : file);
        const auto      when = [](const QDateTime& t) { return t.isValid() ? QLocale(QLocale::English, QLocale::UnitedKingdom).toString(t, "d MMM yyyy 'at' HH:mm") : QString(); };
        if (f.exists() && !f.filePath().isEmpty()) {
            say("File", "Name", f.fileName());
            say("File", "Folder", f.path());
            say("File", "Size", sized(f.size()));
            say("File", "Created", when(f.birthTime()));
            say("File", "Modified", when(f.lastModified()));
        }
        QVariantMap out;
        if (l.picture()) {
            const auto    bytes = l.source->bytes();
            Picture::Info i;
            const auto    image = Picture::read(bytes, l.source->name, &i);
            w.check();
            say("Image", "Kind", i.format.toUpper() + (l.source->info.moving ? QStringLiteral(", %1 frames").arg(l.source->info.frames) : QString()));
            say("Image", "Dimensions", QStringLiteral("%1 × %2 pixels").arg(l.size.width()).arg(l.size.height()));
            const double million = l.size.width() * l.size.height() / 1e6;
            if (million >= 0.1) say("Image", "Megapixels", QString::number(million, 'f', 1));
            if (i.dpi > 0) {
                say("Image", "Resolution", QString::number(i.dpi) + " dpi");
                const auto cm = l.size / i.dpi * 2.54;
                say("Image", "Print Size", QString::number(cm.width(), 'f', 1) + QStringLiteral(" × ") + QString::number(cm.height(), 'f', 1) + " cm");
            }
            say("Image", "Color Profile", i.profile);
            say("Image", "Bit Depth", QString::number(l.source->info.depth) + " bits");
            say("Image", "Transparency", i.clear ? "Yes" : "No");
            const auto told = Exif::read(bytes);
            for (const auto& e : told.facts)
                if (l.forget < (e.group == "place" ? 1 : 2)) say(e.group == "camera" ? "Camera" : e.group == "place" ? "Location" : "Image", e.name, e.value);
            out["placed"] = told.placed && l.forget < 1;
            out["told"]   = told.hasMore && l.forget < 2;
        } else {
            if (l.source && l.source->pdf) {
                const auto& p = l.source->pdf->facts();
                say("Document", "Title", state.title);
                say("Document", "Author", state.author);
                say("Document", "Subject", state.subject);
                say("Document", "Keywords", state.keywords);
                say("Document", "Pages", QString::number(n));
                say("Document", "Page Size", pageSize(l.seen()));
                say("Document", "PDF Version", p.version);
                say("Document", "Created", when(p.made));
                say("Document", "Created With", p.creator);
                say("Document", "PDF Producer", p.producer);
                say("Document", "Signed", p.signed_ ? "Yes (saving changes invalidates the signature)" : "");
                say("Permissions", "Password", state.locking == Binder::Order::Set || (state.locking == Binder::Order::Keep && p.encrypted) ? "Yes" : "None");
                say("Permissions", "Printing", p.print ? "Allowed" : "Not Allowed");
                say("Permissions", "Copying", p.copy ? "Allowed" : "Not Allowed");
                say("Permissions", "Changes", p.change ? "Allowed" : "Not Allowed");
                for (const auto& font : l.source->pdf->fonts(w.stop())) say("Fonts", font.name, font.type + (font.embedded ? "" : ", not embedded"));
            } else
                say("Document", "Page Size", pageSize(l.seen()));
        }
        w.check();
        out["facts"] = all;
        return QVariant(out);
    }, [=, this](const QVariant& v) { if (m_nextInspected == 0) emit inspected(id, v.toMap()); next(); }, [=, this](const QString& t) { if (!t.isEmpty() && m_nextInspected == 0) emit inspected(id, {{"facts", QVariantList{QVariantMap{{"group", "File"}, {"name", "Error"}, {"value", t}}}}}); next(); });
}
QVariantMap Folio::attached() const {
    QVariantMap all;
    if (m_main && m_main->pdf)
        for (const auto& a : m_main->pdf->attached()) all[a.name] = double(a.size);
    return all;
}
