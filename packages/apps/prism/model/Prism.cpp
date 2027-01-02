#include "Prism.hpp"
#include "core/Colour.hpp"
#include "core/Develop.hpp"
#include "core/Draw.hpp"
#include "core/Reader.hpp"
#include "core/Smooth.hpp"

#include <QTimer>
#include <QClipboard>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusUnixFileDescriptor>
#include <QDBusArgument>
#include <QDir>
#include <QDirIterator>
#include <QCollator>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QStandardPaths>
#include <QThreadPool>
#include <QUuid>
#include <algorithm>
#include <cmath>
#include <fcntl.h>
#include <unistd.h>

namespace {
    QString dataFolder(const Prism::Homes& h) { return h.data.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) : h.data; }
    QStringList picturesIn(const QString& folder) {
        QStringList all;
        for (const auto& i : QDir(folder).entryInfoList(QDir::Files | QDir::Readable))
            if (Picture::isPicture(i.filePath())) all << i.filePath();
        QCollator c;                                           // 2 before 10
        c.setNumericMode(true);
        c.setCaseSensitivity(Qt::CaseInsensitive);
        std::sort(all.begin(), all.end(), [&](const QString& a, const QString& b) { return c.compare(a, b) < 0; });
        return all;
    }
}

Prism::Prism(Homes homes, Seals::Key key, std::unique_ptr<Printers> printers, QObject* parent)
    : QObject(parent), m_data(dataFolder(homes)), m_originals(std::make_shared<Originals>(m_data + "/originals")), m_seals(m_data + "/signatures", std::move(key)), m_printing(std::move(printers)) {
    qRegisterMetaType<Folio*>();
    QDir().mkpath(m_data);
    QFile::setPermissions(m_data, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    load();
    // Nobody has looked for a while: the large pictures go, and are read again in a moment when one comes back.
    auto* away = new QTimer(this);
    away->setSingleShot(true);
    away->setInterval(20000);
    connect(away, &QTimer::timeout, this, [] { Press::the().rest(); });
    connect(qApp, &QGuiApplication::applicationStateChanged, away, [away](Qt::ApplicationState s) { s == Qt::ApplicationActive ? away->stop() : away->start(); });
}
Prism::~Prism() = default;

void Prism::load() {
    QFile f(m_data + "/places.json");
    if (!f.open(QIODevice::ReadOnly))
        return;
    const auto all = QJsonDocument::fromJson(f.readAll()).object();
    m_recents      = all["recents"].toVariant().toStringList();
    m_places       = all["places"].toObject().toVariantMap();
}
void Prism::store() {
    while (m_places.size() > 400) {                            // the one that was not looked at for longest
        auto old = m_places.begin();
        for (auto it = m_places.begin(); it != m_places.end(); ++it) if (it.value().toMap()["when"].toDouble() < old.value().toMap()["when"].toDouble()) old = it;
        m_places.erase(old);
    }
    try { Safe::write(m_data + "/places.json", QJsonDocument(QJsonObject{{"recents", QJsonArray::fromStringList(m_recents)}, {"places", QJsonObject::fromVariantMap(m_places)}}).toJson(QJsonDocument::Compact)); } catch (const Trouble&) {}
}
QVariantList Prism::recents() const {
    QVariantList all;
    for (const auto& r : m_recents) {
        const QFileInfo i(r);
        if (i.exists()) all << QVariantMap{{"path", r}, {"name", i.fileName()}, {"place", i.dir().dirName()}, {"image", "image://prism/" + QString::fromLatin1(QUrl::toPercentEncoding(r))}};
    }
    return all;
}
void Prism::remember(const QString& path) {
    m_recents.removeAll(path);
    m_recents.prepend(path);
    while (m_recents.size() > 24) m_recents.removeLast();
    store();
    emit recentsChanged();
}
QVariantMap Prism::place(const QString& path) const { return m_places[path].toMap(); }
void Prism::keepPlace(const QString& path, const QVariantMap& place) {
    if (path.isEmpty())
        return;
    auto p = m_places[path].toMap();
    for (auto it = place.begin(); it != place.end(); ++it) p[it.key()] = it.value();
    p["when"]      = double(QDateTime::currentSecsSinceEpoch());
    m_places[path] = p;
    store();
}
void Prism::forgetAll() {
    m_recents.clear();
    m_places.clear();
    m_originals->forgetAll();
    store();
    emit recentsChanged();
}
double Prism::kept() const { return double(m_originals->size()); }

// ---- opening --------------------------------------------------------------------------------------------------------------------------
int Prism::open(const QVariantList& urls, const QString& password) {
    const int   ticket = ++m_ticket;
    QStringList paths;
    for (const auto& u : urls) {
        const auto s = u.toString();
        const auto p = s.startsWith('/') ? s : u.toUrl().toLocalFile();
        if (!p.isEmpty()) paths << QDir::cleanPath(p);
    }
    ++m_opening;
    emit openingChanged();
    const QPointer<Prism> self(this);
    QThreadPool::globalInstance()->start([self, ticket, paths, password, originals = m_originals] {
        QStringList files;
        for (const auto& p : paths) {
            if (!QFileInfo(p).isDir()) { files << p; continue; }
            auto inside = picturesIn(p);
            if (inside.isEmpty())                              // a folder of PDFs
                for (const auto& i : QDir(p).entryInfoList({"*.pdf", "*.PDF"}, QDir::Files | QDir::Readable, QDir::Name)) if (inside.size() < 12) inside << i.filePath();
            if (inside.isEmpty()) QMetaObject::invokeMethod(qApp, [=] { if (self) emit self->failed(ticket, QFileInfo(p).fileName(), "There are no images in this folder."); });
            files += inside;
        }
        QList<Loaded> pictures;
        for (const auto& f : files) {
            const auto l = Folio::load(f, password.toUtf8(), originals.get());
            if (l.trouble.isEmpty() && l.need == Loaded::Nothing && l.kind == "pictures") { pictures << l; continue; }
            QMetaObject::invokeMethod(qApp, [self, l, f, ticket] {
                if (!self) return;
                if (!l.trouble.isEmpty()) emit self->failed(ticket, QFileInfo(f).fileName(), l.trouble);
                else if (l.need != Loaded::Nothing) emit self->locked(ticket, f, l.need == Loaded::WrongPassword);
                else {
                    self->remember(l.path);
                    emit self->opened(ticket, new Folio({l}, self->m_originals, self));
                }
            });
        }
        QMetaObject::invokeMethod(qApp, [self, pictures, ticket] {
            if (!self) return;
            if (!pictures.isEmpty()) {
                if (pictures.size() <= 3) for (const auto& p : pictures) self->remember(p.path);
                emit self->opened(ticket, new Folio(pictures, self->m_originals, self));
            }
            --self->m_opening;
            emit self->openingChanged();
            emit self->finished(ticket);
        });
    });
    return ticket;
}
Folio* Prism::blank(double wide, double high) { return new Folio({Folio::blank({wide, high})}, m_originals, this); }
Folio* Prism::pasted() {
    const auto* d = QGuiApplication::clipboard()->mimeData();
    if (!d)
        return nullptr;
    const auto image = d->hasImage() ? qvariant_cast<QImage>(d->imageData()) : QImage();
    return image.isNull() ? nullptr : new Folio({Folio::picture(image, "Pasted Image.png")}, m_originals, this);
}
void Prism::close(Folio* folio) {
    if (!folio)
        return;
    folio->work()->stop();
    folio->deleteLater();
    Press::the().forget();                                     // its pages need not be kept
}
QStringList Prism::around(const QString& path) const { return picturesIn(QFileInfo(path).path()); }

// ---- others -------------------------------------------------------------------------------------------------------------------------------
void Prism::show(const QString& path) {
    auto call = QDBusMessage::createMethodCall("org.freedesktop.FileManager1", "/org/freedesktop/FileManager1", "org.freedesktop.FileManager1", "ShowItems");
    call << QStringList{QUrl::fromLocalFile(path).toString(QUrl::FullyEncoded)} << QString();
    QDBusConnection::sessionBus().asyncCall(call);
}
void Prism::openWith(const QString& path) {
    const int fd = ::open(QFile::encodeName(path).constData(), O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return emit failed(0, QFileInfo(path).fileName(), "The file no longer exists.");
    QDBusUnixFileDescriptor given;
    given.giveFileDescriptor(fd);
    Portal::ask("OpenURI", "OpenFile", {QString(), QVariant::fromValue(given)}, {{"ask", true}, {"writable", true}}, [self = QPointer(this)](bool, const QVariantMap& r) {
        if (self && r.contains("missing")) emit self->failed(0, "Open With", "The list of apps is not available in this session.");
    });
}
bool Prism::toBin(const QString& path) {
    if (!QFile::moveToTrash(path))
        return false;
    m_recents.removeAll(path);
    m_originals->forget(path);
    store();
    emit recentsChanged();
    return true;
}
void Prism::copyFile(const QString& path) {
    auto* d = new QMimeData;
    d->setUrls({QUrl::fromLocalFile(path)});
    QGuiApplication::clipboard()->setMimeData(d);
}
void Prism::copied(std::function<QImage()> make) {             // made beside the window; the clipboard has it when it is done
    Press::the().pool().start([self = QPointer(this), make = std::move(make)] {
        QImage  i;
        QString trouble;
        try { i = make(); } catch (const Trouble& t) { trouble = t.text; }
        QMetaObject::invokeMethod(qApp, [self, i, trouble] {
            if (!self) return;
            if (!i.isNull()) QGuiApplication::clipboard()->setImage(i);
            else if (!trouble.isEmpty()) emit self->failed(0, "Copy", trouble);
        });
    }, 4);
}
void Prism::copyPicture(Folio* folio, double leaf, const QRectF& area) {
    if (!folio || !folio->leaf(quint64(leaf)))
        return;
    auto o  = folio->order(quint64(leaf));
    o.scale = o.leaf.picture() ? 1 : 200 / 72.;
    o.area  = area;
    o.file  = true;
    copied([o] { return Press::the().sheet(o); });
}
void Prism::copyArea(Folio* folio, const QVariantMap& area) {
    const auto* l = folio ? folio->leaf(quint64(area["leaf"].toDouble())) : nullptr;
    if (!l || !l->picture())
        return;
    copied([l = *l, area] { const auto whole = Press::the().picture(l); return Develop::cut(whole, Recipe::mask(whole, area)); });
}
QUrl Prism::dragged(Folio* folio, const QVariantList& leaves) {
    const auto what = folio ? folio->take(leaves) : QList<Leaf>();
    if (what.isEmpty())
        return {};
    if (what.size() == 1 && folio->pictures() && !folio->dirty() && !what[0].source->path.isEmpty())
        return QUrl::fromLocalFile(what[0].source->path);      // the file itself
    QList<int> which;
    for (const auto& l : what) which << folio->at(l.id);
    try {
        Work::Watch w;
        const auto  base = QFileInfo(folio->title()).completeBaseName();
        const auto  path = Safe::free(m_drags.filePath(folio->pictures() ? base + ".png" : what.size() == 1 ? base + QStringLiteral(" page %1.pdf").arg(which[0] + 1) : base + " pages.pdf"));
        if (folio->pictures()) {
            auto o = folio->order(what[0].id);
            o.file = true;
            Safe::write(path, Picture::write(Press::the().sheet(o), "png", 90));
        } else
            Safe::write(path, Folio::written(folio->state(), which, {}, w));
        return QUrl::fromLocalFile(path);
    } catch (const Trouble& t) {
        emit failed(0, folio->title(), t.text);
        return {};
    }
}
QString Prism::suggested(Folio* folio, const QString& ending) const {
    if (!folio)
        return {};
    const auto now  = folio->path();
    const auto base = QFileInfo(folio->title()).completeBaseName();
    const auto in   = now.isEmpty() ? QStandardPaths::writableLocation(folio->pictures() ? QStandardPaths::PicturesLocation : QStandardPaths::DocumentsLocation) : QFileInfo(now).path();
    const auto path = in + '/' + base + '.' + ending;
    return path == now ? in + '/' + base + " copy." + ending : path;
}
bool Prism::exists(const QString& path) const { return QFile::exists(path); }
double Prism::weight(const QString& path) const { return double(QFileInfo(path).size()); }

// ---- signatures ------------------------------------------------------------------------------------------------------------------------------
QVariantList Prism::signatures() {
    QVariantList all;
    for (const auto& s : m_seals.all()) {
        QVariantList points;
        for (const auto& p : s.points) points << p;
        const double ratio = s.image.isNull() ? s.wide : double(s.image.width()) / std::max(1, s.image.height());
        all << QVariantMap{{"id", s.id}, {"name", s.name}, {"points", points}, {"wide", 0.03}, {"ratio", ratio}, {"image", s.image}};
    }
    return all;
}
QString Prism::seals() { const auto s = m_seals.state(); return s == Seals::Encrypted ? "encrypted" : s == Seals::Open ? "open" : "shut"; }
QString Prism::addSignature(const QVariantList& strokes) {
    QList<QPolygonF> lines;
    QRectF           box;
    for (const auto& s : strokes) {
        const auto n = s.toList();
        QPolygonF  line;
        for (qsizetype i = 0; i + 1 < n.size(); i += 2) line << QPointF(n[i].toDouble(), n[i + 1].toDouble());
        if (line.isEmpty()) continue;
        if (line.size() == 1) line << line[0] + QPointF(0.5, 0);
        const auto b = line.boundingRect();
        box = box.isNull() ? b : QRectF(QPointF(std::min(box.left(), b.left()), std::min(box.top(), b.top())), QPointF(std::max(box.right(), b.right()), std::max(box.bottom(), b.bottom())));
        lines << line;
    }
    if (lines.isEmpty() || std::max(box.width(), box.height()) < 8)
        return {};
    box.setHeight(std::max(box.height(), box.width() / 12));
    box.setWidth(std::max(box.width(), box.height() / 3));
    Signature s;
    s.id   = QUuid::createUuid().toString(QUuid::WithoutBraces);
    s.wide = box.width() / box.height();
    for (qsizetype k = 0; k < lines.size(); ++k) {
        if (k) s.points << QPointF(-1, -1);
        for (const auto& p : lines[k]) s.points << QPointF((p.x() - box.x()) / box.width(), (p.y() - box.y()) / box.height());
    }
    m_seals.add(s);
    emit signaturesChanged();
    return s.id;
}
void Prism::signatureFrom(const QUrl& url) {
    const auto path = url.toLocalFile();
    const QPointer<Prism> self(this);
    QThreadPool::globalInstance()->start([self, path] {
        QImage  ink;
        QString why;
        try {
            ink = Develop::ink(Picture::read(Safe::read(path, 200 << 20), path), Qt::black);
            if (ink.isNull()) why = "No signature was found in this image.";
        } catch (const Trouble& t) { why = t.text; }
        QMetaObject::invokeMethod(qApp, [self, ink, why, path] {
            if (!self) return;
            if (ink.isNull()) return emit self->failed(0, QFileInfo(path).fileName(), why);
            Signature s;
            s.id    = QUuid::createUuid().toString(QUuid::WithoutBraces);
            s.image = ink;
            self->m_seals.add(s);
            emit self->signaturesChanged();
        });
    });
}
void Prism::removeSignature(const QString& id) {
    m_seals.remove(id);
    emit signaturesChanged();
}

// ---- what there is to choose from ---------------------------------------------------------------------------------------------------------------
QVariantList Prism::formats() const {
    QVariantList all;
    for (const auto& f : Picture::formats()) all << QVariantMap{{"id", f.id}, {"name", f.name}, {"ending", f.ending}, {"quality", f.quality}, {"clear", f.clear}};
    return all;
}
QVariantList Prism::stamps() const {
    QVariantList all;
    for (const auto& s : Draw::stamps()) all << QVariantMap{{"id", s.id}, {"title", s.title}, {"words", s.words}, {"colour", s.colour}};
    return all;
}
QVariantList Prism::ticks() const {
    QVariantList all;
    for (const auto& s : Draw::ticks()) all << QVariantMap{{"id", s.id}, {"title", s.title}};
    return all;
}
bool Prism::reads() const { return Reader::ready(); }

// ---- colours -----------------------------------------------------------------------------------------------------------------------------------------
QVariantMap Prism::colour(const QColor& c) const { return Colour::words(c); }
double      Prism::contrast(const QColor& a, const QColor& b) const { return Colour::contrast(a, b); }
QColor      Prism::ofWavelength(double nm) const { return Colour::ofWavelength(nm); }
void        Prism::pickScreen() {
    Portal::ask("Screenshot", "PickColor", {QString()}, {}, [self = QPointer(this)](bool ok, const QVariantMap& r) {
        if (!self) return;
        if (r.contains("missing")) return emit self->failed(0, "Pick Color", "Colors cannot be picked from the screen in this session.");
        if (!ok || !r["color"].canConvert<QDBusArgument>()) return;
        const auto a = r["color"].value<QDBusArgument>();      // (ddd), sRGB
        double     red = 0, green = 0, blue = 0;
        a.beginStructure();
        a >> red >> green >> blue;
        a.endStructure();
        emit self->screenPicked(QColor::fromRgbF(float(std::clamp(red, 0., 1.)), float(std::clamp(green, 0., 1.)), float(std::clamp(blue, 0., 1.))));
    });
}

// ---- one Prism for all windows ------------------------------------------------------------------------------------------------------------------------------
namespace {
    constexpr auto NAME = "org.dynos.Prism", PATH = "/org/dynos/Prism";
    const auto MARKS = QStringLiteral("markup:");              // no path: it goes before them
}
class PrismInstance : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.dynos.Prism")
  public:
    explicit PrismInstance(Prism& p) : QObject(&p), m_prism(p) {}
  public slots:
    void Open(const QStringList& paths) {
        QVariantList all;
        for (const auto& p : paths) if (p.startsWith('/')) all << QUrl::fromLocalFile(p);
        emit m_prism.wanted(all, paths.contains(MARKS));
    }

  private:
    Prism& m_prism;
};
QStringList Bus::absolute(const QStringList& given) {
    QStringList all;
    for (const auto& g : given)
        if (const auto p = g.startsWith("file:") ? QUrl(g).toLocalFile() : g; !p.isEmpty() && !p.contains("://")) all << QDir::cleanPath(QDir::current().absoluteFilePath(p));
    return all;
}
bool Bus::handedOver(const QStringList& given, bool marks) {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || bus.registerService(NAME))
        return false;
    auto open = QDBusMessage::createMethodCall(NAME, PATH, NAME, "Open");
    open << (marks ? QStringList{MARKS} : QStringList{}) + absolute(given);
    return bus.call(open, QDBus::Block, 3000).type() == QDBusMessage::ReplyMessage; // it does not answer: then we do it
}
void Bus::serve(Prism& prism) {
    if (auto bus = QDBusConnection::sessionBus(); bus.isConnected()) bus.registerObject(PATH, new PrismInstance(prism), QDBusConnection::ExportAllSlots);
}
#include "Prism.moc"
