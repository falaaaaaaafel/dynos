#include "Vault.hpp"
#include "../core/Archive.hpp"
#include "../core/Convert.hpp"
#include "../core/Files.hpp"
#include "../core/Names.hpp"
#include "../core/Tags.hpp"
#include "../core/Tidy.hpp"
#include "../core/Tools.hpp"
#include "Apps.hpp"
#include "Recent.hpp"

#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QDrag>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QPixmap>
#include <QProcess>
#include <QQuickItem>
#include <QQuickItemGrabResult>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <sys/stat.h>

namespace {
    constexpr auto GNOME = "x-special/gnome-copied-files", KDE = "application/x-kde-cutselection"; // how others say "cut"

    QMimeData* pack(const QStringList& paths) {
        QList<QUrl> urls;
        for (const auto& path : paths)
            urls << QUrl::fromLocalFile(path);
        auto* data = new QMimeData;
        data->setUrls(urls);
        data->setText(paths.join('\n'));
        return data;
    }
    dev_t diskOf(const QString& path) {
        struct stat s;
        return ::stat(Files::bytes(path), &s) == 0 ? s.st_dev : 0;
    }
}

Vault::Vault(QObject* parent) : QObject(parent) {
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, [this] {
        const auto* data = QGuiApplication::clipboard()->mimeData();
        if (!m_cut.isEmpty() && (!data || paths(data) != m_cut))
            m_cut.clear();                                     // something else was copied since
        emit clipboardChanged();
    });
    connect(&m_places, &Places::failed, this, &Vault::problem);
}

QString Vault::home() const { return QDir::homePath(); }

// ---- clipboard and dragging --------------------------------------------------------------------------------------------
QStringList Vault::paths(const QMimeData* data) const {
    QStringList all;
    for (const auto& url : data->urls())
        if (url.isLocalFile())
            all << QDir::cleanPath(url.toLocalFile());
    return all;
}
bool Vault::canPaste() const {
    const auto* data = QGuiApplication::clipboard()->mimeData();
    return data && data->hasUrls();
}
void Vault::copy(const QStringList& paths, bool cut) {
    if (paths.isEmpty())
        return;
    auto*      data = pack(paths);
    QByteArray list = cut ? "cut" : "copy";
    for (const auto& url : data->urls())
        list += '\n' + url.toEncoded();
    data->setData(GNOME, list);
    data->setData(KDE, cut ? "1" : "0");
    m_cut = cut ? paths : QStringList();
    QGuiApplication::clipboard()->setMimeData(data);
    emit clipboardChanged();
}
void Vault::paste(const QString& into, bool move) {
    const auto* data = QGuiApplication::clipboard()->mimeData();
    if (!data || into.isEmpty())
        return;
    const auto what = paths(data);
    move |= data->data(KDE) == "1" || data->data(GNOME).startsWith("cut");
    if (what.isEmpty())
        return;
    m_jobs.start(move ? "move" : "copy", what, into);
    if (move)
        QGuiApplication::clipboard()->clear();                 // they are no longer where it says
}
QString Vault::usual(const QStringList& paths, const QString& into) const {
    return !paths.isEmpty() && diskOf(QFileInfo(paths.first()).path()) == diskOf(into) ? "move" : "copy";
}
void Vault::take(const QStringList& urls, const QString& into, const QString& verb) {
    QStringList what;
    for (const auto& u : urls)
        if (const auto url = u.startsWith('/') ? QUrl::fromLocalFile(u) : QUrl(u); url.isLocalFile())
            what << QDir::cleanPath(url.toLocalFile());
    if (what.isEmpty())
        return;
    if (into == "trash:")
        m_jobs.start("trash", what);
    else if (!into.startsWith('/'))
        emit problem("Nothing can be put here.");
    else
        m_jobs.start(verb.isEmpty() ? usual(what, into) : verb, what, into);
}
void Vault::letGo(const QQuickItem* in) const {
    if (auto* window = in->window())
        if (auto* holder = window->mouseGrabberItem())
            holder->ungrabMouse();
}
bool Vault::drag(QQuickItem* from, const QStringList& paths, QObject* picture) {
    auto* drag = new QDrag(from);
    drag->setMimeData(pack(paths));
    if (const auto* grabbed = qobject_cast<QQuickItemGrabResult*>(picture)) {
        auto image = grabbed->image();
        image.setDevicePixelRatio(from->window() ? from->window()->effectiveDevicePixelRatio() : 1);
        drag->setPixmap(QPixmap::fromImage(image));
        drag->setHotSpot({int(image.deviceIndependentSize().width() / 2), 8});
    }
    return drag->exec(Qt::CopyAction | Qt::MoveAction | Qt::LinkAction, Qt::CopyAction) != Qt::IgnoreAction;
}

// ---- opening ---------------------------------------------------------------------------------------------------------------
void Vault::open(const QStringList& paths) {
    Recent::add(paths);
    for (const auto& path : paths)
        if (path.endsWith(".app", Qt::CaseInsensitive) && QFileInfo(path).isDir())
            QProcess::startDetached("dynos-app", {"open", path}); // others would open the folder that it is
        else if (unpack(path))
            continue;
        else if (const auto app = Apps::standard(entry(path)["mime"].toString()); !app.isEmpty()) { // not by the portal: it asks which app, every time
            if (const auto why = Apps::open(app, {path}); !why.isEmpty())
                emit problem(why);
        } else if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
            emit problem(QStringLiteral("No app can open “%1”.").arg(QFileInfo(path).fileName()));
}
bool Vault::unpack(const QString& path) {
    // Archives are the only files that the system gives to us (etc/xdg/mimeapps.list).
    if (const auto e = Entries::of(path); !e || e->folder || Apps::standard(e->mime) != "org.dynos.Vault.desktop")
        return false;
    m_jobs.start("extract", {path}, QFileInfo(path).path());
    return true;
}
QVariantList Vault::apps(const QString& mime) const { return Apps::forType(mime); }
void Vault::openWith(const QString& app, const QStringList& paths, bool always) {
    if (always && !paths.isEmpty())
        Apps::setStandard(app, entry(paths.first())["mime"].toString());
    if (const auto why = Apps::open(app, paths); !why.isEmpty())
        emit problem(why);
    Recent::add(paths);
}
void Vault::setOpener(const QString& app, const QString& path) { Apps::setStandard(app, entry(path)["mime"].toString()); }
bool Vault::hasTerminal() const { return Tools::missing({"dynos-quantum"}).isEmpty(); }
void Vault::terminal(const QString& folder) { QProcess::startDetached("dynos-quantum", {}, folder); }
QString Vault::original(const QString& path) const {
    const auto to = QFileInfo(path).symLinkTarget();
    return QFileInfo::exists(to) ? to : QString();
}
bool Vault::hasAirDrop() const { return Tools::missing({"t2drop", "dynos-airdrop"}).isEmpty(); }
void Vault::airDrop(const QStringList& paths) { QProcess::startDetached("dynos-airdrop", QStringList{"share"} + paths); }
bool Vault::canPrint(const QStringList& mimes) const {
    static const QRegularExpression  PRINTS("^(text/|image/(png|jpeg|gif|tiff|bmp|webp|hei[cf]|avif|jxl|svg\\+xml)$|application/(pdf|postscript|rtf|msword|vnd\\.(ms-(excel|powerpoint)|openxmlformats-officedocument\\.|oasis\\.opendocument\\.)))");
    return !mimes.isEmpty() && Tools::missing({"dynos-printers"}).isEmpty() && std::all_of(mimes.begin(), mimes.end(), [](const QString& m) { return PRINTS.match(m).hasMatch(); });
}
void Vault::print(const QStringList& paths) {
    auto* const p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p](int code) {
        if (code)
            emit problem(QString::fromUtf8(p->readAllStandardError()).trimmed());
        p->deleteLater();
    });
    p->start("dynos-printers", QStringList{"print"} + paths);
}

// ---- what the sheets and menus ask ---------------------------------------------------------------------------------------
QVariantList Vault::targets(const QStringList& mimes) const { return Convert::targets(mimes); }
QString Vault::downloads() const {
    const auto folder = QDir::cleanPath(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
    return folder == home() || !QFileInfo(folder).isDir() ? QString() : folder;
}
QVariantMap Vault::tidying(const QString& by, int days) const {
    constexpr qsizetype SHOWN = 4;                             // names of each folder; the others are counted
    QVariantList        groups;
    QStringList         what, folders;
    try {
        const auto all = Tidy::plan(downloads(), by == "year" ? Tidy::By::KindAndYear : Tidy::By::Kind, days);
        for (qsizetype i = 0; i < all.size();) {
            QStringList names;
            qint64      size  = 0;
            const auto  start = i;
            for (; i < all.size() && all[i].folder == all[start].folder; ++i) {
                what << all[i].path;
                folders << all[i].folder;
                size += all[i].size;
                if (names.size() < SHOWN)
                    names << all[i].name;
            }
            groups << QVariantMap{{"folder", all[start].folder}, {"files", names}, {"count", i - start}, {"more", i - start - names.size()}, {"sizeText", Say::size(size)}};
        }
    } catch (const Trouble& t) {
        return {{"wrong", t.what}, {"groups", QVariantList()}, {"what", QStringList()}, {"folders", QStringList()}};
    }
    return {{"wrong", ""}, {"groups", groups}, {"what", what}, {"folders", folders}};
}
int Vault::untidies() const {
    const auto marks = Tidy::Record(Tidy::Record::usual()).marks();
    return int(std::count_if(marks.begin(), marks.end(), [](const Tidy::Mark& m) { return !m.folder; }));
}
QStringList Vault::formats() const { return Tools::missing({"bsdtar"}).isEmpty() ? Archive::formats() : QStringList(); }
bool Vault::isArchive(const QString& mime) const { return Archive::is(mime); }
QString Vault::wrongName(const QString& name) const { return Names::wrong(name); }
QVariantList Vault::colours() const { return Tags::colours(); }
QVariantMap Vault::entry(const QString& path) const {
    const auto e = Entries::of(path);
    return e ? e->map() : QVariantMap();
}
QVariantList Vault::renamed(const QStringList& paths, const QVariantMap& how) const {
    QList<Names::File> files;
    for (const auto& path : paths) {
        const auto e = Entries::of(path);
        files << Names::File{QFileInfo(path).fileName(), e && e->folder, QDateTime::fromSecsSinceEpoch(e ? e->modified : 0)};
    }
    const auto   to    = Names::renamed(files, how);
    const auto   dir   = QFileInfo(paths.value(0)).path();
    const auto   wrong = Names::problems(files, to, [&](const QString& name) { return Files::look(Files::bytes(dir + '/' + name)); });
    QVariantList all;
    for (qsizetype i = 0; i < files.size(); ++i)
        all << QVariantMap{{"from", files[i].name}, {"to", to[i]}, {"wrong", wrong[i]}};
    return all;
}
QVariantList Vault::templates() const {
    QVariantList all;
    const auto   folder = QStandardPaths::writableLocation(QStandardPaths::TemplatesLocation);
    if (!folder.isEmpty() && folder != QDir::homePath())
        for (const auto& f : QDir(folder).entryInfoList(QDir::Files, QDir::Name))
            all << QVariantMap{{"name", f.fileName()}, {"path", f.filePath()}};
    return all;
}
QVariantList Vault::groups() const {
    QVariantList all;
    for (const auto& id : Entries::groups())
        all << QVariantMap{{"id", id}, {"name", Entries::groupName(id)}};
    return all;
}
QVariantList Vault::way(const QString& path) const {
    QVariantList all;
    for (QString at = path; at.startsWith('/'); at = QFileInfo(at).path()) {
        all.prepend(QVariantMap{{"name", at == "/" ? QStringLiteral("Computer") : QFileInfo(at).fileName()}, {"path", at}});
        if (at == "/")
            break;
    }
    return all;
}
QString Vault::search(const QVariantMap& query) const { return "search:" + QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(Query::from(query).map())).toJson(QJsonDocument::Compact)); }
QVariantMap Vault::query(const QString& location) const { return QJsonDocument::fromJson(location.mid(7).toUtf8()).object().toVariantMap(); }
