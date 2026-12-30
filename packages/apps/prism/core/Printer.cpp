#include "Printer.hpp"
#include "Safe.hpp"

#include <QRegularExpression>
#include <algorithm>
#include <cmath>
#include <cups/cups.h>

namespace {
    struct Free { void operator()(cups_dinfo_t* i) const { cupsFreeDestInfo(i); } };
    struct Dests {
        cups_dest_t* all = nullptr;
        int          count = 0;
        Dests() { count = cupsGetDests2(CUPS_HTTP_DEFAULT, &all); }
        ~Dests() { cupsFreeDests(count, all); }
        cups_dest_t* find(const QString& id) const {
            const auto parts = id.split('/');
            return cupsGetDest(parts[0].toUtf8().constData(), parts.size() > 1 ? parts[1].toUtf8().constData() : nullptr, count, all);
        }
    };
    QString option(const cups_dest_t& d, const char* name) { return QString::fromUtf8(cupsGetOption(name, d.num_options, d.options)); }

    class Cups : public Printers {
        QList<PrinterFacts> all() override {
            const Dests         dests;
            QList<PrinterFacts> list;
            for (int i = 0; i < dests.count; ++i) {
                const auto&  d = dests.all[i];
                PrinterFacts p;
                p.id    = QString::fromUtf8(d.name) + (d.instance ? '/' + QString::fromUtf8(d.instance) : QString());
                p.name  = option(d, "printer-info");
                p.place = option(d, "printer-location");
                p.usual = d.is_default;
                if (p.name.isEmpty())
                    p.name = QString::fromUtf8(d.name).replace('_', ' ');
                if (option(d, "printer-state") == "5")
                    p.trouble = "Paused";
                else if (option(d, "printer-is-accepting-jobs") == "false")
                    p.trouble = "Not accepting jobs";
                else if (option(d, "printer-state-reasons").contains("media-empty"))
                    p.trouble = "Out of paper";
                list << p;
            }
            return list;
        }
        void facts(PrinterFacts& p) override {
            const Dests dests;
            auto*       d = dests.find(p.id);
            if (!d)
                return;
            const std::unique_ptr<cups_dinfo_t, Free> info(cupsCopyDestInfo(CUPS_HTTP_DEFAULT, d));
            if (!info)
                return;
            p.bothSides = cupsCheckDestSupported(CUPS_HTTP_DEFAULT, d, info.get(), CUPS_SIDES, CUPS_SIDES_TWO_SIDED_PORTRAIT);
            p.colour    = cupsCheckDestSupported(CUPS_HTTP_DEFAULT, d, info.get(), CUPS_PRINT_COLOR_MODE, CUPS_PRINT_COLOR_MODE_COLOR) || cupsCheckDestSupported(CUPS_HTTP_DEFAULT, d, info.get(), CUPS_PRINT_COLOR_MODE, CUPS_PRINT_COLOR_MODE_AUTO);
            const auto points = [](int hundredths) { return hundredths / 2540. * 72; };
            const auto add    = [&](const cups_size_t& s) {
                if (s.width <= 0 || s.length <= 0 || std::any_of(p.media.begin(), p.media.end(), [&](const Media& m) { return m.id == s.media; }))
                    return;
                Media m{QString::fromUtf8(s.media), {}, QSizeF(points(s.width), points(s.length)), points(std::max({s.left, s.right, s.top, s.bottom}))};
                m.name = mediaName(m.id, m.size);
                p.media << m;
            };
            cups_size_t s{};
            for (int i = 0, n = std::min(400, cupsGetDestMediaCount(CUPS_HTTP_DEFAULT, d, info.get(), CUPS_MEDIA_FLAGS_DEFAULT)); i < n; ++i)
                if (cupsGetDestMediaByIndex(CUPS_HTTP_DEFAULT, d, info.get(), i, CUPS_MEDIA_FLAGS_DEFAULT, &s))
                    add(s);
            if (cupsGetDestMediaDefault(CUPS_HTTP_DEFAULT, d, info.get(), CUPS_MEDIA_FLAGS_DEFAULT, &s)) {
                add(s);
                p.medium = QString::fromUtf8(s.media);
            }
        }
        int print(const PrintJob& j, const QByteArray& pdf) override {
            const Dests dests;
            auto*       d = dests.find(j.printer);
            if (!d)
                throw Trouble("The printer is no longer available.");
            const std::unique_ptr<cups_dinfo_t, Free> info(cupsCopyDestInfo(CUPS_HTTP_DEFAULT, d));
            if (!info)
                throw Trouble("The printer is not responding.");
            cups_option_t* options = nullptr;
            int            n       = 0;
            const auto     say     = [&](const char* k, const QByteArray& v) { n = cupsAddOption(k, v.constData(), n, &options); };
            for (int i = 0; i < d->num_options; ++i)           // what was set for this printer in the settings
                if (!QByteArray(d->options[i].name).startsWith("printer-") && !QByteArray(d->options[i].name).startsWith("device-"))
                    say(d->options[i].name, d->options[i].value);
            say(CUPS_COPIES, QByteArray::number(std::clamp(j.copies, 1, 999)));
            if (!j.media.isEmpty())
                say(CUPS_MEDIA, j.media.toUtf8());
            say(CUPS_SIDES, j.sides == PrintJob::LongEdge ? CUPS_SIDES_TWO_SIDED_PORTRAIT : j.sides == PrintJob::ShortEdge ? CUPS_SIDES_TWO_SIDED_LANDSCAPE : CUPS_SIDES_ONE_SIDED);
            say(CUPS_PRINT_COLOR_MODE, j.colour ? CUPS_PRINT_COLOR_MODE_COLOR : CUPS_PRINT_COLOR_MODE_MONOCHROME);
            say("multiple-document-handling", j.collate ? "separate-documents-collated-copies" : "separate-documents-uncollated-copies");
            say("print-scaling", "none");                      // Prism has laid it out already
            int        id     = 0;
            const auto title  = j.title.toUtf8();
            const auto failed = [&] { cupsFreeOptions(n, options); return Trouble("The document could not be printed: " + QString::fromUtf8(cupsLastErrorString()) + '.'); };
            if (cupsCreateDestJob(CUPS_HTTP_DEFAULT, d, info.get(), &id, title.constData(), n, options) > IPP_STATUS_OK_CONFLICTING)
                throw failed();
            if (cupsStartDestDocument(CUPS_HTTP_DEFAULT, d, info.get(), id, title.constData(), CUPS_FORMAT_PDF, n, options, 1) != HTTP_STATUS_CONTINUE)
                throw failed();
            for (qsizetype at = 0; at < pdf.size(); at += 65536)
                if (cupsWriteRequestData(CUPS_HTTP_DEFAULT, pdf.constData() + at, size_t(std::min<qsizetype>(65536, pdf.size() - at))) != HTTP_STATUS_CONTINUE)
                    throw failed();
            if (cupsFinishDestDocument(CUPS_HTTP_DEFAULT, d, info.get()) > IPP_STATUS_OK_CONFLICTING)
                throw failed();
            cupsFreeOptions(n, options);
            return id;
        }
    };
}

std::unique_ptr<Printers> Printers::cups() { return std::make_unique<Cups>(); }

QString Printers::mediaName(const QString& id, const QSizeF& points) {
    static const QRegularExpression iso("^(?:iso|jis)_([ab]\\d+)_"), known("^(?:na|oe|om|jpn|prc|roc)_([a-z0-9-]+)_");
    if (const auto m = iso.match(id); m.hasMatch())
        return (id.startsWith("jis") ? "JIS " : "") + m.captured(1).toUpper();
    if (const auto m = known.match(id); m.hasMatch() && m.captured(1).contains(QRegularExpression("[a-z]{3}"))) {
        auto s = m.captured(1).replace('-', ' ');
        s[0]   = s[0].toUpper();
        return s;
    }
    const auto mm = points / 72 * 25.4;
    return QStringLiteral("%1 × %2 mm").arg(std::lround(mm.width())).arg(std::lround(mm.height()));
}
