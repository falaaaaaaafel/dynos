#include "Printing.hpp"

#include <QVariantMap>
#include <algorithm>
#include <cmath>
#include <utility>

Printing::Printing(std::unique_ptr<Printers> printers, QObject* parent) : QObject(parent), m_printers(std::move(printers)) {}
Printing::~Printing() = default;

QVariantList Printing::printers() const {
    QVariantList all;
    for (const auto& p : m_all) {
        QVariantList media;
        for (const auto& m : p.media) media << QVariantMap{{"id", m.id}, {"name", m.name}, {"wide", m.size.width()}, {"high", m.size.height()}, {"margin", m.margin}};
        all << QVariantMap{{"id", p.id}, {"name", p.name}, {"place", p.place}, {"usual", p.usual}, {"colour", p.colour}, {"bothSides", p.bothSides}, {"media", media}, {"medium", p.medium}, {"trouble", p.trouble}};
    }
    return all;
}
void Printing::find() {
    m_finder.start({}, [printers = m_printers](Work::Watch&) { return QVariant::fromValue(printers->all()); }, [this](const QVariant& v) {
        m_all = v.value<QList<PrinterFacts>>();
        emit changed();
    }, [this](const QString& t) { m_trouble = t; emit changed(); });
    emit changed();
}
void Printing::about(const QString& id) {
    const auto i = std::find_if(m_all.begin(), m_all.end(), [&](const PrinterFacts& p) { return p.id == id; });
    if (i == m_all.end() || !i->media.isEmpty())
        return;
    m_asker.start({}, [printers = m_printers, p = *i](Work::Watch&) mutable { printers->facts(p); return QVariant::fromValue(p); }, [this](const QVariant& v) {
        const auto p = v.value<PrinterFacts>();
        for (auto& o : m_all) if (o.id == p.id) o = p;
        emit changed();
    }, [this](const QString&) { emit changed(); });
    emit changed();
}

// Each page keeps its shape. Several on a sheet lie in the grid that makes them largest; the paper turns if that helps.
QList<QList<Binder::Place>> Printing::lay(const QList<QSizeF>& pages, QSizeF& paper, double margin, int per, const QString& fit, const QString& lies) {
    if (pages.isEmpty())
        return {};
    per = std::clamp(per, 1, 16);
    const double gap = per > 1 ? 10 : 0;
    const auto   first = pages[0];
    struct Grid { int across = 1, down = 1; double scale = 0; bool side = false; } best;
    for (const bool side : {false, true}) {
        if (lies == "upright" && side) continue;
        if (lies == "sideways" && !side) continue;
        const QSizeF p = (paper.width() > paper.height()) == side ? paper : paper.transposed();
        for (int a = 1; a <= per; ++a) {
            const int d = (per + a - 1) / a;
            if (a * d - per >= std::max(a, d)) continue;       // a whole row would stay empty
            const double w = (p.width() - 2 * margin - (a - 1) * gap) / a, h = (p.height() - 2 * margin - (d - 1) * gap) / d;
            if (w <= 0 || h <= 0) continue;
            const double s = std::min(w / first.width(), h / first.height());
            if (s > best.scale * 1.0001) best = {a, d, s, side};
        }
    }
    if ((paper.width() > paper.height()) != best.side) paper.transpose();
    const double w = (paper.width() - 2 * margin - (best.across - 1) * gap) / best.across, h = (paper.height() - 2 * margin - (best.down - 1) * gap) / best.down;
    QList<QList<Binder::Place>> all;
    for (qsizetype i = 0; i < pages.size(); ++i) {
        if (i % per == 0) all << QList<Binder::Place>();
        const int    n = int(i % per);
        const auto   s = pages[i];
        const QRectF cell(margin + (n % best.across) * (w + gap), margin + (n / best.across) * (h + gap), w, h);
        double       k = std::min(w / s.width(), h / s.height());
        if (per == 1 && fit == "actual") k = 1;
        else if (per == 1 && fit == "fill") k = std::max(paper.width() / s.width(), paper.height() / s.height());
        QRectF at(QPointF(), s * k);
        at.moveCenter(per == 1 && fit != "fit" ? QRectF(QPointF(), paper).center() : cell.center());
        all.last() << Binder::Place{int(i), at};
    }
    return all;
}

void Printing::prepare(Folio* folio, const QVariantMap& how) {
    if (!folio)
        return;
    if (m_maker.running()) {                                   // the newest wish counts
        m_next = [this, f = QPointer(folio), how] { if (f) prepare(f, how); };
        m_maker.stop();
        return;
    }
    m_next = {};
    QVariantList leaves = how["leaves"].toList();
    if (leaves.isEmpty()) for (int i = 0; i < folio->count(); ++i) leaves << folio->leafAt(i);
    QList<int> which;
    for (const auto& l : leaves) if (const int i = folio->indexOf(l.toDouble()); i >= 0) which << i;
    std::sort(which.begin(), which.end());
    auto state    = folio->state();
    state.locking = Binder::Order::Remove;                     // the printer cannot type a password
    if (!how.value("marks", true).toBool())
        for (auto& l : state.leaves) l.marks.removeIf([](const Mark& m) { return m.kind != Mark::Redact; });
    m_trouble.clear();
    m_maker.start({}, [state, which, how](Work::Watch& w) {
        const auto pdf = Folio::written(state, which, {{"flat", true}}, w);
        const auto doc = Pdf::open(pdf, {}, nullptr);
        if (!doc) throw Trouble("The pages could not be prepared.");
        QList<QSizeF> sizes;
        for (int i = 0; i < doc->pages(); ++i) sizes << doc->size(i);
        QSizeF     paper(how.value("wide", 595.).toDouble(), how.value("high", 842.).toDouble());
        const auto sheets = lay(sizes, paper, how.value("margin", 18.).toDouble(), how.value("per", 1).toInt(), how.value("fit", "fit").toString(), how.value("lies", "auto").toString());
        return QVariant(Binder::impose(pdf, {}, paper, sheets, how["frames"].toBool(), w.stop()));
    }, [this](const QVariant& v) {
        m_pdf = v.toByteArray();
        const auto old = std::move(m_sheets);
        const auto now = Folio::paged(m_pdf, "Paper");
        if (now.trouble.isEmpty())
            m_sheets = std::make_unique<Folio>(QList<Loaded>{now}, nullptr);
        else
            m_trouble = now.trouble;
        emit changed();
        if (const auto next = std::exchange(m_next, {})) next();   // it sets m_next itself: what runs must not lie in there
    }, [this](const QString& t) {
        if (!t.isEmpty()) m_trouble = t;
        emit changed();
        if (const auto next = std::exchange(m_next, {})) next();
    });
    emit changed();
}
void Printing::print(const QVariantMap& how) {
    if (m_pdf.isEmpty())
        return;
    PrintJob job;
    job.printer = how["printer"].toString();
    job.title   = how["title"].toString();
    job.media   = how["media"].toString();
    job.copies  = std::clamp(how.value("copies", 1).toInt(), 1, 999);
    job.colour  = how.value("colour", true).toBool();
    job.collate = how.value("collate", true).toBool();
    job.sides   = how["sides"] == "long" ? PrintJob::LongEdge : how["sides"] == "short" ? PrintJob::ShortEdge : PrintJob::One;
    m_sender.start("Printing", [printers = m_printers, job, pdf = m_pdf](Work::Watch&) { return QVariant(printers->print(job, pdf)); }, [this](const QVariant& v) { emit changed(); emit printed(v.toInt()); }, [this](const QString& t) { m_trouble = t; emit changed(); });
    emit changed();
}
void Printing::done() {
    m_maker.stop();
    m_next = {};
    m_pdf.clear();
    m_sheets.reset();
    m_trouble.clear();
    emit changed();
}
