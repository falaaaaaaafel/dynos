#include "Pdf.hpp"

#include <QBuffer>
#include <QUrl>
#include <algorithm>
#include <cmath>
#include <poppler-form.h>
#include <poppler-link.h>
#include <poppler-qt6.h>
#include <poppler-version.h>

namespace {
    void quiet(const QString&, const QVariant&) {}             // it reports every flaw of a file; what matters is told in the window
    const auto silenced = [] { Poppler::setDebugErrorFunction(quiet, {}); return true; }();
    QString key(int page, int id) { return QString::number(page) + '/' + QString::number(id); }

    QString address(const QString& given) {
        const QUrl url(given.trimmed(), QUrl::TolerantMode);
        const auto kind = url.scheme().toLower();
        if (kind == "http" || kind == "https" || kind == "mailto")
            return url.toString(QUrl::FullyEncoded);
        return kind.isEmpty() && given.startsWith("www.") ? "https://" + given : QString();
    }
    Pdf::Field::Kind kindOf(const Poppler::FormField& f) {
        switch (f.type()) {
            case Poppler::FormField::FormButton:
                switch (static_cast<const Poppler::FormFieldButton&>(f).buttonType()) {
                    case Poppler::FormFieldButton::CheckBox: return Pdf::Field::Tick;
                    case Poppler::FormFieldButton::Radio: return Pdf::Field::Radio;
                    default: return Pdf::Field::Button;
                }
            case Poppler::FormField::FormText: return Pdf::Field::Text;
            case Poppler::FormField::FormChoice: return Pdf::Field::Choice;
            default: return Pdf::Field::Signature;
        }
    }
    QVariant valueOf(const Poppler::FormField& f) {
        switch (f.type()) {
            case Poppler::FormField::FormButton: return static_cast<const Poppler::FormFieldButton&>(f).state();
            case Poppler::FormField::FormText: return static_cast<const Poppler::FormFieldText&>(f).text();
            case Poppler::FormField::FormChoice: {
                const auto& c = static_cast<const Poppler::FormFieldChoice&>(f);
                if (c.isEditable() && !c.editChoice().isEmpty())
                    return c.editChoice();
                QVariantList all;
                for (const int i : c.currentChoices()) all << i;
                return all;
            }
            default: return {};
        }
    }
    int alignOf(Qt::Alignment a) { return a & Qt::AlignHCenter ? 1 : a & Qt::AlignRight ? 2 : 0; }
}

struct Pdf::Inside {
    std::unique_ptr<Poppler::Document>                      doc;
    // Pages stay open: what is hidden or filled in belongs to them, and poppler keeps little for each.
    QHash<int, std::shared_ptr<Poppler::Page>>              pages;
    QHash<int, std::vector<std::shared_ptr<Poppler::Annotation>>> notes;
    QHash<int, QList<Poppler::Annotation::Flags>>           first; // their flags as the file has them
    QHash<int, QList<QRectF>>                               hidden;
    QHash<int, std::vector<std::shared_ptr<Poppler::FormField>>>  fields;
    Poppler::Page* page(int i) {
        auto& p = pages[i];
        if (!p)
            p = doc->page(i);
        return p.get();
    }
    const std::vector<std::shared_ptr<Poppler::FormField>>& form(int i) {
        if (!fields.contains(i)) {
            std::vector<std::shared_ptr<Poppler::FormField>> all;
            if (auto* p = page(i))
                for (auto& f : p->formFields())
                    all.push_back(std::move(f));
            fields[i] = std::move(all);
        }
        return fields[i];
    }
};

Pdf::~Pdf() = default;

std::shared_ptr<Pdf> Pdf::open(const QByteArray& bytes, const QByteArray& password, Answer* answer) {
    Q_UNUSED(silenced)
    Answer  none;
    Answer& say = answer ? *answer : none;
    say         = Broken;
    // The mark of a PDF may come after some rubbish, but not after much.
    if (!bytes.left(4096).contains("%PDF-"))
        return {};
    std::shared_ptr<Pdf> pdf(new Pdf);
    pdf->d          = std::make_unique<Inside>();
    pdf->m_bytes    = bytes;
    pdf->m_password = password;
    auto& doc       = pdf->d->doc;
    doc             = Poppler::Document::loadFromData(bytes, password, password);
    if (!doc)
        return {};
    if (doc->isLocked()) {
        say = password.isEmpty() ? NeedsPassword : WrongPassword;
        return {};
    }
    doc->setRenderHint(Poppler::Document::Antialiasing);
    doc->setRenderHint(Poppler::Document::TextAntialiasing);
    doc->setRenderHint(Poppler::Document::ThinLineShape);
    doc->setRenderBackend(Poppler::Document::SplashBackend);
    const int n = doc->numPages();
    if (n < 1 || n > 200000)
        return {};
    for (int i = 0; i < n; ++i) {
        const std::unique_ptr<Poppler::Page> p(doc->page(i));  // only for a moment: a thousand open pages would be too many
        auto size = p ? p->pageSizeF() : QSizeF(595, 842);
        if (!(size.width() >= 1 && size.height() >= 1 && size.width() < 1e6 && size.height() < 1e6))
            size = {595, 842};
        pdf->m_sizes << size;
        pdf->m_labels << (p ? p->label() : QString());
    }
    auto& f       = pdf->m_facts;
    const auto v  = doc->getPdfVersion();
    f.title       = doc->title().simplified();
    f.author      = doc->author().simplified();
    f.subject     = doc->subject().simplified();
    f.keywords    = doc->keywords().simplified();
    f.creator     = doc->creator().simplified();
    f.producer    = doc->producer().simplified();
    f.version     = QStringLiteral("%1.%2").arg(v.major).arg(v.minor);
    f.made        = doc->creationDate();
    f.changed     = doc->modificationDate();
    f.encrypted   = doc->isEncrypted();
    f.form        = doc->formType() != Poppler::Document::NoForm;
    f.xfa         = doc->formType() == Poppler::Document::XfaForm;
    f.attachments = doc->hasEmbeddedFiles();
    f.signed_     = !doc->signatures().empty();
    f.print       = doc->okToPrint();
    f.copy        = doc->okToCopy();
    f.change      = doc->okToChange();
    f.notes       = doc->okToAddNotes() || f.change;
    f.fill        = doc->okToFillForm() || f.notes;
    f.assemble    = doc->okToAssemble() || f.change;
    say           = Fine;
    return pdf;
}

void Pdf::hide(int page, const QList<QRectF>& wanted) {
    if (d->hidden.value(page) == wanted)
        return;
    if (!d->notes.contains(page)) {
        std::vector<std::shared_ptr<Poppler::Annotation>> all;
        for (auto& a : d->page(page)->annotations())
            all.push_back(std::move(a));
        for (const auto& a : all)
            d->first[page] << a->flags();
        d->notes[page] = std::move(all);
    }
    // Each wanted place takes the one annotation that fits it best; the same place twice takes two.
    auto&             all  = d->notes[page];
    const auto        size = m_sizes[page];
    std::vector<bool> gone(all.size(), false);
    for (const auto& w : wanted) {
        double best = 2.5;                                     // points, all four sides together
        int    is   = -1;
        for (size_t i = 0; i < all.size(); ++i) {
            if (gone[i] || all[i]->subType() == Poppler::Annotation::AWidget)
                continue;
            const auto   b = all[i]->boundary();
            const QRectF r(b.x() * size.width(), b.y() * size.height(), b.width() * size.width(), b.height() * size.height());
            const double off = std::abs(r.left() - w.left()) + std::abs(r.top() - w.top()) + std::abs(r.right() - w.right()) + std::abs(r.bottom() - w.bottom());
            if (off < best) {
                best = off;
                is   = int(i);
            }
        }
        if (is >= 0)
            gone[size_t(is)] = true;
    }
    for (size_t i = 0; i < all.size(); ++i) {
        const auto was = all[i]->flags(), is = gone[i] ? was | Poppler::Annotation::Hidden : d->first[page][i];
        if (was != is)
            all[i]->setFlags(is);
    }
    d->hidden[page] = wanted;
}

QImage Pdf::render(int page, double scale, const QRectF& given, const QList<QRectF>& hidden, const Stop& stop) {
    const QMutexLocker held(&m_lock);
    auto*              p = page >= 0 && page < pages() ? d->page(page) : nullptr;
    if (!p || !(scale > 0) || (stop && stop()))
        return {};
    hide(page, hidden);
    const QRectF whole(QPointF(), m_sizes[page]), area = given.isEmpty() ? whole : given & whole;
    const QRect  px = QRectF(area.topLeft() * scale, area.size() * scale).toAlignedRect();
    if (px.isEmpty() || qint64(px.width()) * px.height() > 200'000'000)
        return {};
    // It may be told to stop half-way, which matters for maps and plans.
    const auto end = [](const QVariant& v) { const auto* f = static_cast<const Stop*>(v.value<const void*>()); return f && *f && (*f)(); };
    const auto on  = [](const QVariant&) { return false; };
    auto image = p->renderToImage(72 * scale, 72 * scale, px.x(), px.y(), px.width(), px.height(), Poppler::Page::Rotate0, nullptr, on, end, QVariant::fromValue(static_cast<const void*>(&stop)));
    if (stop && stop())
        return {};
    if (image.format() != QImage::Format_RGB32 && !image.isNull())
        image = image.convertToFormat(QImage::Format_RGB32);
    return image;
}

Pdf::Inside* Pdf::reader() {
    if (!m_reader) {
        m_reader      = std::make_unique<Inside>();
        m_reader->doc = Poppler::Document::loadFromData(m_bytes, m_password, m_password);
    }
    if (m_reader->pages.size() > 60) m_reader->pages.clear();  // a search goes through all of them
    return m_reader->doc ? m_reader.get() : d.get();
}
void Pdf::ahead(int page) {
    words(page);
    links(page);
    if (hasFields()) fields(page);
}

WordsPtr Pdf::words(int page) {
    const auto known = [&] { const QMutexLocker held(&m_known); return m_words.value(page); };
    if (const auto have = known())
        return have;
    const QMutexLocker held(&m_reading);
    if (const auto have = known())
        return have;
    QList<Words::Word> all;
    if (auto* p = page >= 0 && page < pages() ? reader()->page(page) : nullptr)
        for (const auto& t : p->textList()) {
            Words::Word w;
            w.text = t->text();
            w.box  = t->boundingBox();
            w.space = t->hasSpaceAfter();
            for (int i = 0; i < w.text.size(); ++i)
                w.letters << t->charBoundingBox(i);
            if (!w.text.trimmed().isEmpty() && w.box.isValid())
                all << w;
        }
    auto words = std::make_shared<const Words>(Words::inColumns(std::move(all)));
    const QMutexLocker known_(&m_known);
    if (m_words.size() > 60)                                   // a page of a book takes a quarter of a megabyte
        m_words.clear();
    m_words[page] = words;
    if (!m_texts.contains(page)) m_letters += words->size();
    if (m_letters > 40'000'000) {
        m_texts.clear();
        m_letters = words->size();
    }
    m_texts[page] = words->text();
    return words;
}

QString Pdf::text(int page) {
    {
        const QMutexLocker known(&m_known);
        if (const auto it = m_texts.constFind(page); it != m_texts.constEnd()) return *it;
    }
    return words(page)->text();
}

QList<Pdf::Link> Pdf::links(int page) {
    {
        const QMutexLocker known(&m_known);
        if (const auto it = m_links.constFind(page); it != m_links.constEnd()) return *it;
    }
    const QMutexLocker held(&m_reading);
    QList<Link>        all;
    auto*              p = page >= 0 && page < pages() ? reader()->page(page) : nullptr;
    if (!p)
        return all;
    const auto size = m_sizes[page];
    for (const auto& l : p->links()) {
        Link       n;
        const auto a = l->linkArea().normalized();
        n.area       = QRectF(a.x() * size.width(), a.y() * size.height(), a.width() * size.width(), a.height() * size.height());
        if (l->linkType() == Poppler::Link::Browse)
            n.url = address(static_cast<const Poppler::LinkBrowse&>(*l).url());
        else if (l->linkType() == Poppler::Link::Goto) {
            const auto& g = static_cast<const Poppler::LinkGoto&>(*l);
            if (!g.isExternal()) {
                n.page = g.destination().pageNumber() - 1;
                n.y    = g.destination().isChangeTop() ? std::clamp(g.destination().top(), 0., 1.) * this->size(n.page).height() : 0;
            }
        }
        if (n.page >= 0 || !n.url.isEmpty())
            all << n;
    }
    const QMutexLocker known(&m_known);
    if (m_links.size() > 400) m_links.clear();
    m_links[page] = all;
    return all;
}

QList<Pdf::Heading> Pdf::outline() {
    const QMutexLocker held(&m_reading);
    QList<Heading>     all;
    const std::function<void(const QVector<Poppler::OutlineItem>&, int)> down = [&](const QVector<Poppler::OutlineItem>& items, int depth) {
        for (const auto& i : items) {
            if (all.size() > 20000 || depth > 32)              // a file may lead round in circles
                return;
            Heading h{i.name().simplified(), -1, 0, depth, i.isOpen()};
            if (const auto to = i.destination(); to && to->pageNumber() > 0) {
                h.page = to->pageNumber() - 1;
                h.y    = to->isChangeTop() ? std::clamp(to->top(), 0., 1.) * size(h.page).height() : 0;
            }
            if (!h.title.isEmpty())
                all << h;
            if (i.hasChildren())
                down(i.children(), depth + 1);
        }
    };
    down(reader()->doc->outline(), 0);
    return all;
}

QList<Pdf::Field> Pdf::fields(int page) {
    if (!m_facts.form || page < 0 || page >= pages())
        return {};
    {
        const QMutexLocker known(&m_known);
        if (const auto it = m_fields.constFind(page); it != m_fields.constEnd()) return *it;
    }
    const QMutexLocker held(&m_lock);
    const int          filled = m_filled;
    QList<Field>       all;
    const auto size = m_sizes[page];
    for (const auto& f : d->form(page)) {
        if (!f->isVisible())
            continue;
        Field      n;
        const auto r = f->rect().normalized();
        n.id    = f->id();
        n.kind  = kindOf(*f);
        n.box   = QRectF(r.x() * size.width(), r.y() * size.height(), r.width() * size.width(), r.height() * size.height());
        n.name  = f->fullyQualifiedName();
        n.label = f->uiName();
        n.fixed = f->isReadOnly();
        n.value = valueOf(*f);
        if (n.kind == Field::Text) {
            const auto& t = static_cast<const Poppler::FormFieldText&>(*f);
            n.lines  = t.textType() == Poppler::FormFieldText::Multiline;
            n.secret = t.isPassword();
            n.most   = std::max(0, t.maximumLength());
            n.size   = t.getFontSize();
            n.align  = alignOf(t.textAlignment());
            n.fixed |= t.isRichText() || t.textType() == Poppler::FormFieldText::FileSelect;
        } else if (n.kind == Field::Choice) {
            const auto& c = static_cast<const Poppler::FormFieldChoice&>(*f);
            n.choices  = c.choices();
            n.editable = c.isEditable();
            n.several  = c.multiSelect();
            n.lines    = c.choiceType() == Poppler::FormFieldChoice::ListBox;
        }
        all << n;
    }
    if (filled == m_filled) {
        const QMutexLocker known(&m_known);
        m_fields[page] = all;
    }
    return all;
}

bool Pdf::set(int page, int id, const QVariant& value) {
    const QMutexLocker held(&m_lock);
    if (page < 0 || page >= pages())
        return false;
    for (const auto& f : d->form(page)) {
        if (f->id() != id)
            continue;
        const auto was = valueOf(*f);
        if (was == value)
            return false;
        // A round button takes the others of its group with it: what those were belongs to the state before.
        QList<std::pair<int, std::shared_ptr<Poppler::FormField>>> group{{page, f}};
        if (kindOf(*f) == Field::Radio) {
            const auto others = static_cast<const Poppler::FormFieldButton&>(*f).siblings();
            for (int i = 0; i < pages() && group.size() <= others.size(); ++i)
                for (const auto& o : d->form(i))
                    if (others.contains(o->id()))
                        group << std::pair{i, o};
        }
        for (const auto& [at, one] : group)
            if (const auto k = key(at, one->id()); !m_first.contains(k))
                m_first[k] = valueOf(*one);
        switch (f->type()) {
            case Poppler::FormField::FormButton: static_cast<Poppler::FormFieldButton&>(*f).setState(value.toBool()); break;
            case Poppler::FormField::FormText: static_cast<Poppler::FormFieldText&>(*f).setText(value.toString()); break;
            case Poppler::FormField::FormChoice: {
                auto& c = static_cast<Poppler::FormFieldChoice&>(*f);
                if (value.typeId() == QMetaType::QString)
                    c.setEditChoice(value.toString());
                else {
                    QList<int> all;
                    for (const auto& v : value.toList())
                        if (v.toInt() >= 0 && v.toInt() < c.choices().size()) all << v.toInt();
                    c.setCurrentChoices(all);
                }
                break;
            }
            default: return false;
        }
        ++m_filled;
        {
            const QMutexLocker known(&m_known);                // others read these at the same time: a search, and the pages that are drawn ahead
            m_fields.clear();
            m_words.remove(page);
            m_texts.remove(page);
        }
        for (const auto& [at, one] : group) {
            const auto k = key(at, one->id());
            if (const auto now = valueOf(*one); now == m_first[k])
                m_values.remove(k);
            else
                m_values[k] = now;
        }
        return true;
    }
    return false;
}

QHash<QString, QVariant> Pdf::values() const {
    const QMutexLocker held(&m_lock);
    return m_values;
}
void Pdf::restore(const QHash<QString, QVariant>& values) {
    const QMutexLocker held(&m_lock);
    if (values == m_values)
        return;
    // First what is off again, then what is on: a group of round buttons ends up right this way.
    const auto put = [&](const QString& k, const QVariant& v) { const auto at = k.indexOf('/'); set(k.left(at).toInt(), k.mid(at + 1).toInt(), v); };
    for (const bool on : {false, true})
        for (auto it = m_first.constBegin(); it != m_first.constEnd(); ++it) {
            const auto v = values.value(it.key(), it.value());
            if ((v.typeId() == QMetaType::Bool && v.toBool()) == on)
                put(it.key(), v);
        }
    for (auto it = values.constBegin(); it != values.constEnd(); ++it)
        if (!m_first.contains(it.key()))
            put(it.key(), it.value());
}

QByteArray Pdf::filled() {
    const QMutexLocker held(&m_lock);
    if (m_values.isEmpty())
        return m_bytes;
    for (const int page : d->hidden.keys())                    // what is only not shown must not be hidden in the file
        hide(page, {});
    QByteArray out;
    QBuffer    buffer(&out);
    buffer.open(QIODevice::WriteOnly);
    const auto c = d->doc->pdfConverter();
    c->setOutputDevice(&buffer);
    c->setPDFOptions(Poppler::PDFConverter::WithChanges);
    return c->convert() ? out : QByteArray();
}

QList<Pdf::Font> Pdf::fonts(const Stop& stop) {
    QList<Font>                            all;
    std::unique_ptr<Poppler::FontIterator> it;
    {
        const QMutexLocker held(&m_reading);
        it = reader()->doc->newFontIterator();
    }
    while (!(stop && stop())) {
        const QMutexLocker held(&m_reading);                   // page by page, so that others get their turn
        if (!it->hasNext())
            break;
        for (const auto& f : it->next()) {
            auto       name = f.name();
            const auto plus = name.indexOf('+');               // "ABCDEF+Inter": a part of it was embedded
            if (plus == 6) name = name.mid(7);
            if (name.isEmpty()) name = "Unnamed";
            if (std::none_of(all.begin(), all.end(), [&](const Font& have) { return have.name == name && have.type == f.typeName(); }))
                all << Font{name, f.typeName(), f.isEmbedded()};
        }
    }
    std::sort(all.begin(), all.end(), [](const Font& a, const Font& b) { return a.name.localeAwareCompare(b.name) < 0; });
    return all;
}

QList<Pdf::Attached> Pdf::attached() {
    const QMutexLocker held(&m_lock);
    QList<Attached>    all;
    for (auto* f : d->doc->embeddedFiles())
        if (f && f->isValid())
            all << Attached{f->name(), f->description(), f->size(), f->data()};
    return all;
}
