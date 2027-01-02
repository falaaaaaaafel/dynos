#include "Convert.hpp"
#include "Archive.hpp"
#include "Fit.hpp"
#include "Names.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QUrl>
#include <cerrno>
#include <cmath>
#include <unistd.h>

using namespace Convert;
using Call  = Tools::Call;
using Calls = QList<Call>;

namespace {
    struct Form {
        QString     id, label, group;
        QStringList mimes;
        QString     options;                                   // q: quality, s: size, m: metadata
    };
    const QList<Form> FORMS = {
        {"png", "PNG", "Image", {"image/png"}, "sm"},
        {"jpg", "JPEG", "Image", {"image/jpeg"}, "qsm"},
        {"webp", "WebP", "Image", {"image/webp"}, "qsm"},
        {"avif", "AVIF", "Image", {"image/avif"}, "qsm"},
        {"heic", "HEIC", "Image", {"image/heif", "image/heic"}, "qsm"},
        {"tiff", "TIFF", "Image", {"image/tiff"}, "sm"},
        {"gif", "GIF", "Image", {"image/gif"}, "s"},
        {"bmp", "BMP", "Image", {"image/bmp"}, "s"},
        {"ico", "Icon", "Image", {"image/vnd.microsoft.icon", "image/x-icon"}, ""},
        {"svg", "SVG", "Image", {"image/svg+xml", "image/svg+xml-compressed"}, ""},
        {"jxl", "JPEG XL", "Image", {"image/jxl"}, ""},
        {"psd", "Photoshop", "Image", {"image/vnd.adobe.photoshop"}, ""},
        {"pdf", "PDF", "Document", {"application/pdf"}, ""},
        {"mp3", "MP3", "Sound", {"audio/mpeg"}, "qm"},
        {"m4a", "M4A (AAC)", "Sound", {"audio/mp4", "audio/x-m4b"}, "qm"},
        {"flac", "FLAC", "Sound", {"audio/flac"}, "m"},
        {"wav", "WAV", "Sound", {"audio/vnd.wave", "audio/x-wav"}, "m"},
        {"ogg", "Ogg Vorbis", "Sound", {"audio/x-vorbis+ogg", "audio/ogg"}, "qm"},
        {"opus", "Opus", "Sound", {"audio/x-opus+ogg"}, "qm"},
        {"aac", "AAC", "Sound", {"audio/aac"}, ""},
        {"aiff", "AIFF", "Sound", {"audio/x-aiff"}, ""},
        {"wma", "WMA", "Sound", {"audio/x-ms-wma"}, ""},
        {"mp4", "MP4", "Video", {"video/mp4", "video/x-m4v"}, "qsm"},
        {"mov", "MOV", "Video", {"video/quicktime"}, "qsm"},
        {"mkv", "MKV", "Video", {"video/x-matroska", "video/matroska"}, "qsm"},
        {"webm", "WebM", "Video", {"video/webm"}, "qsm"},
        {"avi", "AVI", "Video", {"video/x-msvideo", "video/vnd.avi"}, ""},
        {"wmv", "WMV", "Video", {"video/x-ms-wmv"}, ""},
        {"flv", "FLV", "Video", {"video/x-flv"}, ""},
        {"mpg", "MPEG", "Video", {"video/mpeg", "video/mp2t"}, ""},
        {"3gp", "3GP", "Video", {"video/3gpp"}, ""},
        {"docx", "Word", "Document", {"application/vnd.openxmlformats-officedocument.wordprocessingml.document"}, ""},
        {"odt", "OpenDocument Text", "Document", {"application/vnd.oasis.opendocument.text"}, ""},
        {"md", "Markdown", "Document", {"text/markdown"}, ""},
        {"html", "Web Page", "Document", {"text/html", "application/xhtml+xml"}, ""},
        {"txt", "Plain Text", "Document", {"text/plain"}, ""},
        {"rtf", "Rich Text", "Document", {"application/rtf", "text/rtf"}, ""},
        {"epub", "EPUB", "Document", {"application/epub+zip"}, ""},
        {"xlsx", "Excel", "Table", {"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet"}, ""},
        {"ods", "OpenDocument Table", "Table", {"application/vnd.oasis.opendocument.spreadsheet"}, ""},
        {"csv", "CSV", "Table", {"text/csv"}, ""},
        {"pptx", "PowerPoint", "Slides", {"application/vnd.openxmlformats-officedocument.presentationml.presentation"}, ""},
        {"odp", "OpenDocument Slides", "Slides", {"application/vnd.oasis.opendocument.presentation"}, ""},
        {"zip", "ZIP", "Archive", {"application/zip"}, ""},
        {"7z", "7-Zip", "Archive", {"application/x-7z-compressed"}, ""},
        {"tar.gz", "tar.gz", "Archive", {"application/x-compressed-tar"}, ""},
        {"tar.zst", "tar.zst", "Archive", {"application/x-zstd-compressed-tar"}, ""},
        {"tar", "tar", "Archive", {"application/x-tar"}, ""},
        {"tar.xz", "tar.xz", "Archive", {"application/x-xz-compressed-tar"}, ""},
        {"tar.bz2", "tar.bz2", "Archive", {"application/x-bzip-compressed-tar", "application/x-bzip2-compressed-tar"}, ""},
        {"rar", "RAR", "Archive", {"application/vnd.rar", "application/x-rar"}, ""},
    };
    const Form* form(const QString& id) {
        for (const auto& f : FORMS)
            if (f.id == id)
                return &f;
        return nullptr;
    }

    // ---- pictures ------------------------------------------------------------------------------------------------
    Calls magick(const Task& t) {
        // Of something that moves only the first picture, where the target stands still.
        const bool  still = QStringList{"gif", "webp", "avif", "heic", "psd"}.contains(t.from) && !QStringList{"gif", "webp"}.contains(t.to);
        QStringList a;
        if (t.from == "svg")
            a << "-background" << "none" << "-density" << "288";
        a << t.in + (still ? "[0]" : "") << "-auto-orient";
        if (t.size > 0)
            a << "-resize" << QStringLiteral("%1x%1>").arg(t.size); // never larger than it was
        if (t.to == "jpg")
            a << "-background" << "white" << "-alpha" << "remove";  // there is nothing to see through in a JPEG
        if (t.to == "ico")
            a << "-resize" << "256x256>" << "-define" << "icon:auto-resize=256,128,64,48,32,16";
        if (!t.metadata)                                            // the colour profile is no secret, and without it colours change
            a << "+profile" << "!icc,*" << "+set" << "comment" << "-define" << "png:exclude-chunks=tEXt,zTXt,iTXt,eXIf,tIME,date";
        if (form(t.to)->options.contains('q'))
            a << "-quality" << QString::number(t.quality);
        return {{"magick", a << t.out()}};
    }
    Calls pages(const Task& t) {
        QStringList a = t.to == "png" ? QStringList{"-png"} : QStringList{"-jpeg", "-jpegopt", QStringLiteral("quality=%1").arg(t.quality)};
        a << (t.size > 0 ? QStringList{"-scale-to", QString::number(t.size)} : QStringList{"-r", "200"});
        return {{"pdftoppm", a << t.in << t.work + "/out"}};
    }
    Calls words(const Task& t) { return {{"pdftotext", {"-layout", t.in, t.out()}}}; }

    // ---- reading the words in a picture ------------------------------------------------------------------------------
    // All languages that are installed, as Prism does it.
    QString languages() {
        QStringList all;
        const auto  own = qEnvironmentVariable("TESSDATA_PREFIX");
        for (const auto& folder : own.isEmpty() ? QStringList{"/usr/share/tessdata", "/usr/share/tesseract-ocr/5/tessdata"} : QStringList{own}) {
            for (const auto& file : QDir(folder).entryList({"*.traineddata"}, QDir::Files))
                if (const auto name = file.chopped(12); name != "osd" && name != "equ")
                    all << name;
            if (!all.isEmpty())
                break;
        }
        return all.isEmpty() ? QStringLiteral("eng") : all.join('+');
    }
    // It was taught with letters about thirty pixels high: between these two sides a page has them.
    constexpr int PAGE_LEAST = 1600, PAGE_MOST = 5000, PAGE_DOTS = 300;
    Call          tesseract(const Task& t, const QString& in) { return {"tesseract", {in, t.work + "/out", "-l", languages(), "--dpi", QString::number(PAGE_DOTS), "txt"}}; }
    Calls         read(const Task& t) {
        const auto page = t.step() + "/page.png";
        return {{"magick", {t.in + "[0]", "-auto-orient", "-background", "white", "-alpha", "remove", "-colorspace", "gray", "-resize", QStringLiteral("%1x%1<").arg(PAGE_LEAST), "-resize", QStringLiteral("%1x%1>").arg(PAGE_MOST), page}}, tesseract(t, page)};
    }

    // ---- sound and video -------------------------------------------------------------------------------------------
    Call ffmpeg(const Task& t, const QStringList& how) {
        QStringList a = {"-hide_banner", "-nostdin", "-v", "error", "-protocol_whitelist", "file,pipe", "-progress", "pipe:1", "-i", t.in};
        if (!t.metadata)
            a << "-map_metadata" << "-1" << "-map_chapters" << "-1";
        return {"ffmpeg", a + how + QStringList{t.out()}};
    }
    QStringList soundAs(const Task& t) {
        const auto rate = [&](int low, int high) { return QStringLiteral("%1k").arg(low + (high - low) * t.quality / 100 / 16 * 16); };
        if (t.to == "mp3") return {"-c:a", "libmp3lame", "-b:a", rate(64, 320)};
        if (t.to == "m4a") return {"-c:a", "aac", "-b:a", rate(64, 320)};
        if (t.to == "ogg") return {"-c:a", "libvorbis", "-q:a", QString::number(t.quality / 10)};
        if (t.to == "opus") return {"-c:a", "libopus", "-b:a", rate(32, 256)};
        return {"-c:a", t.to == "flac" ? "flac" : "pcm_s16le"};
    }
    Calls sound(const Task& t) {
        // The picture on the cover comes along where it can; the picture of a video never does.
        const bool cover = t.metadata && form(t.from)->group == "Sound" && QStringList{"mp3", "m4a", "flac"}.contains(t.to);
        return {ffmpeg(t, (cover ? QStringList{"-c:v", "copy"} : QStringList{"-vn"}) + soundAs(t))};
    }
    Calls video(const Task& t) {
        const auto high = t.size > 0 ? QStringLiteral("min(%1,ih)").arg(t.size) : QStringLiteral("ih");
        if (t.to == "gif")                                     // its 256 colours are chosen from the video itself
            return {ffmpeg(t, {"-an", "-vf", QStringLiteral("fps=12,scale=-1:'%1':flags=lanczos,split[a][b];[a]palettegen[p];[b][p]paletteuse").arg(t.size > 0 ? high : "min(480,ih)"), "-loop", "0"})};
        QStringList a = {"-vf", QStringLiteral("scale=-2:'trunc(%1/2)*2'").arg(high)}; // the coders want even sizes
        // A constant quality: of the scale that each coder has (lower is better) the useful part.
        if (t.to == "webm")
            a << "-c:v" << "libvpx-vp9" << "-b:v" << "0" << "-row-mt" << "1" << "-crf" << QString::number(50 - t.quality * 32 / 100) << "-c:a" << "libopus";
        else
            a << "-c:v" << "libx264" << "-pix_fmt" << "yuv420p" << "-crf" << QString::number(36 - t.quality * 20 / 100) << "-c:a" << "aac" << "-b:a" << "192k";
        if (t.to == "mp4" || t.to == "mov")
            a << "-movflags" << "+faststart";
        return {ffmpeg(t, a)};
    }
    // Films go to the export of dynOS: it takes the fastest encoder of this computer, measures what comes out, and copies what needs no
    // encoding. Its scale is another one: 70 is what 85 is here, a film that looks like the one it was made from.
    Calls film(const Task& t) {
        QStringList a = {"--progress", "--quality", QString::number(qBound(1, t.quality * 70 / 85, 100))};
        if (t.size > 0)
            a << "--height" << QString::number(t.size);
        if (!t.metadata)
            a << "--no-metadata";
        return {{"dynos-render", a << t.in << t.out()}};
    }
    Calls picture(const Task& t) {
        QStringList a = {"-frames:v", "1"};
        if (t.size > 0)
            a << "-vf" << QStringLiteral("scale='min(%1,iw)':'min(%1,ih)':force_original_aspect_ratio=decrease").arg(t.size);
        if (t.to == "jpg")
            a << "-q:v" << QString::number(qBound(2, 31 - t.quality * 29 / 100, 31));
        return {ffmpeg(t, a)};
    }

    // ---- documents ---------------------------------------------------------------------------------------------------
    Call pandoc(const Task& t, const QString& to, const QString& out) {
        const QMap<QString, QString> reads = {{"md", "markdown"}}, writes = {{"md", "gfm"}, {"txt", "plain"}};
        QStringList a = {"--standalone", "--from", reads.value(t.from, t.from), "--to", writes.value(to, to), "--resource-path", t.folder};
        if (to == "html" || to == "epub")
            a << "--metadata" << "pagetitle:" + t.title << "--metadata" << "title:" + t.title;
        if (to == "html")
            a << "--embed-resources";
        return {"pandoc", a << "--output" << out << t.in};
    }
    Call office(const Task& t, const QString& in, const QString& to, const QString& into = {}, const QString& reader = {}) {
        // Each sheet of a table becomes a file of its own, or all but the first would be lost.
        const auto as = to == "csv" ? QStringLiteral("csv:Text - txt - csv (StarCalc):44,34,76,1,,0,false,true,true,false,false,-1") : to;
        QStringList a{"--headless", "--norestore", "-env:UserInstallation=" + QUrl::fromLocalFile(t.work + "/.profile").toString(QUrl::FullyEncoded)};
        if (!reader.isEmpty())
            a << "--infilter=" + reader;
        return {"soffice", a << "--convert-to" << as << "--outdir" << (into.isEmpty() ? t.work : into) << in};
    }
    Calls written(const Task& t) { return {pandoc(t, t.to, t.out())}; }
    Calls printed(const Task& t) { return {office(t, t.in, t.to)}; }
    Calls bound(const Task& t) {                               // pandoc cannot make a PDF by itself
        const auto between = t.step() + "/out.odt";
        return {pandoc(t, "odt", between), office(t, between, "pdf")};
    }
    Calls shown(const Task& t) {                               // slides, as pictures of their pages
        Task paper = t;
        paper.in   = t.step() + "/in.pdf";
        return Calls{office(t, t.in, "pdf", t.step())} + pages(paper);
    }
    Calls unbound(const Task& t) { return {office(t, t.in, t.to, {}, "writer_pdf_import")}; }
    bool  readsPdf() {                                         // a part of LibreOffice that some systems leave out
        const auto office = QFileInfo(Tools::path("soffice")).canonicalPath();
        return QFileInfo::exists(office + "/xpdfimport") || QFileInfo::exists(office + "/../program/xpdfimport");
    }
    Calls packed(const Task& t) { return {{"bsdtar", QStringList{"-c", "-f", t.out()} + Archive::flags(t.to) + QStringList{"@" + t.in}}}; }

    // ---- what can become what: the first line whose programs are there is taken --------------------------------------
    struct Way {
        QString     from, to;
        QStringList tools;
        Calls (*plan)(const Task&);
        QString note  = {};                                    // what one should know before: what gets lost
        bool (*also)() = nullptr;                              // whether it can, beyond the programs. Such a way is not shown where it cannot
    };
    bool always() { return true; }
    const QList<Way> WAYS = {
        {"png jpg webp avif heic tiff gif bmp ico jxl psd", "png jpg webp avif heic tiff gif bmp ico pdf", {"magick"}, magick},
        {"svg", "png jpg webp", {"magick"}, magick},
        {"png jpg webp tiff gif bmp", "png jpg webp tiff bmp", {"ffmpeg"}, picture},
        {"pdf", "png jpg", {"pdftoppm"}, pages},
        {"pdf", "txt", {"pdftotext"}, words, "A scanned page has no text of its own: its words are read from the picture, with some mistakes."},
        {"pdf", "docx", {"soffice"}, unbound, "It looks the same, but each line becomes a text box of its own, tables become lines, and scanned pages stay pictures. Good for small changes.", readsPdf},
        {"png jpg webp avif heic tiff gif bmp jxl psd", "txt", {"magick", "tesseract"}, read, "The words are read from the picture on this computer. Expect some mistakes.", always},
        {"mp3 m4a flac wav ogg opus aac aiff wma", "mp3 m4a flac wav ogg opus", {"ffmpeg"}, sound},
        {"mp4 mov mkv webm avi wmv flv mpg 3gp", "mp4 mov mkv webm", {"dynos-render"}, film},
        {"mp4 mov mkv webm avi wmv flv mpg 3gp", "mp4 mov mkv webm gif", {"ffmpeg"}, video},
        {"mp4 mov mkv webm avi wmv flv mpg 3gp", "mp3 m4a flac wav ogg opus", {"ffmpeg"}, sound},
        {"gif", "mp4 webm", {"ffmpeg"}, video},
        {"docx odt md html rtf epub", "docx odt md html txt rtf epub", {"pandoc"}, written},
        {"docx odt rtf txt html", "pdf docx odt rtf html", {"soffice"}, printed},
        {"md epub", "pdf", {"pandoc", "soffice"}, bound},
        {"xlsx ods csv", "xlsx ods csv pdf", {"soffice"}, printed},
        {"pptx odp", "pptx odp pdf", {"soffice"}, printed},
        {"pptx odp", "png jpg", {"soffice", "pdftoppm"}, shown, "One picture for each slide, in a folder. Movements and sounds are left out.", always},
        {"zip 7z tar.gz tar.zst tar tar.xz tar.bz2 rar", "zip 7z tar.gz tar.zst", {"bsdtar"}, packed},
    };
    const Way* way(const QString& from, const QString& to, QString* missing = nullptr) {
        const Way* first = nullptr;
        for (const auto& w : WAYS) {
            if (from == to || !w.from.split(' ').contains(from) || !w.to.split(' ').contains(to))
                continue;
            if (Tools::missing(w.tools).isEmpty() && (!w.also || w.also()))
                return &w;
            if (!first && !w.also)
                first = &w;
        }
        if (first && missing)
            *missing = Tools::missing(first->tools);
        return first;
    }

    bool binds(const QString& from) { return from == "pdf" || way(from, "pdf") == way("png", "pdf"); } // pictures, and what has pages already

    // A PDF that is all pictures has nothing to copy out of it: its pages are read instead.
    void readPages(const Task& t, const QString& name, Watch& watch) {
        QFile out(t.out());
        if (!out.open(QIODevice::ReadOnly) || !QString::fromUtf8(out.read(1 << 16)).trimmed().isEmpty())
            return;
        out.close();
        if (!Tools::missing({"tesseract", "pdftoppm"}).isEmpty())
            throw Trouble{QStringLiteral("“%1” has no text, only pictures of it. Tesseract reads those, and it is not installed.").arg(name)};
        Tools::run({"pdftoppm", {"-r", QString::number(PAGE_DOTS), "-gray", "-png", t.in, t.step() + "/page"}}, watch);
        QStringList all;
        for (const auto& page : QDir(t.step()).entryList({"page*.png"}, QDir::Files, QDir::Name)) // the numbers have zeros in front
            all << t.step() + '/' + page;
        QFile list(t.step() + "/pages.txt");
        if (!list.open(QIODevice::WriteOnly) || list.write(all.join('\n').toUtf8() + '\n') < 0)
            throw Trouble{"There is no room for temporary files."};
        list.close();
        Tools::run(tesseract(t, list.fileName()), watch);
    }

    // How long it plays, for the progress. 0: unknown.
    double seconds(const QString& in, Watch& watch) {
        if (!Tools::missing({"ffprobe"}).isEmpty())
            return 0;
        try {
            return Tools::run({"ffprobe", {"-v", "error", "-protocol_whitelist", "file,pipe", "-show_entries", "format=duration", "-of", "default=noprint_wrappers=1:nokey=1", in}}, watch).trimmed().toDouble();
        } catch (const Trouble&) {
            return 0;
        }
    }
}

QString Convert::formOf(const QString& mime) {
    static const auto ids = [] {                               // also by the name this system has for the same type
        QMimeDatabase           db;
        QHash<QString, QString> all;
        for (const auto& f : FORMS)
            for (const auto& m : f.mimes)
                for (const auto& name : {m, db.mimeTypeForName(m).name()})
                    if (!name.isEmpty())
                        all.insert(name, f.id);
        return all;
    }();
    return ids.value(mime);
}

QVariantList Convert::targets(const QStringList& mimes) {
    QVariantList all;
    QStringList  from;                                         // a thousand photos are one question, not a thousand
    for (const auto& mime : mimes)
        if (const auto form = formOf(mime); !from.contains(form))
            from << form;
    const bool joins = mimes.size() > 1 && !from.isEmpty() && std::all_of(from.begin(), from.end(), binds) && Tools::missing({"magick", "qpdf"}).isEmpty();
    for (const auto& f : FORMS) {
        QString     missing;
        QStringList notes;
        bool        can = !from.isEmpty();
        for (const auto& form : std::as_const(from)) {
            const auto* w = way(form, f.id, &missing);
            can           = can && w;
            if (w && !w->note.isEmpty() && !notes.contains(w->note))
                notes << w->note;
        }
        if (can)
            all << QVariantMap{{"id", f.id}, {"label", f.label}, {"group", f.group}, {"quality", f.options.contains('q')}, {"size", f.options.contains('s')}, {"metadata", f.options.contains('m')}, {"missing", missing}, {"note", notes.join(' ')}};
        if (f.id == "pdf" && joins)
            all << QVariantMap{{"id", "one.pdf"}, {"label", "One PDF"}, {"group", f.group}, {"missing", ""}, {"note", "All of them in one PDF, in the order that the folder shows."}};
    }
    const bool fits = !from.isEmpty() && std::all_of(from.begin(), from.end(), [](const QString& f) { const auto tools = Fit::tools(f); return !tools.isEmpty() && Tools::missing(tools).isEmpty(); });
    if (fits) {
        QStringList notes;
        if (from.contains("pdf"))
            notes << "Pictures in a PDF get coarser. Forms can no longer be filled in, and signatures are lost.";
        if (from != QStringList{"pdf"})
            notes << "The copy of a picture is a JPEG, without the camera and the place. What was transparent gets white.";
        for (const auto most : Fit::LIMITS)
            all << QVariantMap{{"id", QStringLiteral("fit:%1").arg(most)}, {"label", "Below " + Fit::label(most)}, {"group", "Smaller"}, {"most", most}, {"missing", ""}, {"note", notes.join(' ')}};
    }
    return all;
}

QList<Tools::Call> Convert::plan(const Task& task) {
    const auto* w = way(task.from, task.to);
    return w ? w->plan(task) : Calls{};
}

QList<Convert::Bytes> Convert::run(const Bytes& path, const Bytes& into, const QVariantMap& how, Watch& watch) {
    Task t;
    const auto name = Files::text(Files::name(path));
    t.from          = formOf(QMimeDatabase().mimeTypeForFile(Files::text(path)).name());
    t.to            = how["to"].toString();
    const auto most = t.to.startsWith("fit:") ? t.to.mid(4).toLongLong() : 0;
    QString    missing;
    if (most > 0 && !Fit::tools(t.from).isEmpty()) {
        missing = Tools::missing(Fit::tools(t.from));
        if (QFileInfo(Files::text(path)).size() <= most)       // the sheet says so before
            return {};
    }
    if (most > 0 ? Fit::tools(t.from).isEmpty() || !missing.isEmpty() : !way(t.from, t.to, &missing) || !missing.isEmpty())
        throw Trouble{missing.isEmpty() ? QStringLiteral("“%1” cannot become this.").arg(name) : missing};
    t.quality  = qBound(1, how.value("quality", 85).toInt(), 100);
    t.size     = qMax(0, how.value("size", 0).toInt());
    t.metadata = how.value("metadata", true).toBool();
    t.title    = name.left(Names::ending(name));
    t.folder   = Files::text(Files::parent(path));

    const auto         target = into.isEmpty() ? Files::parent(path) : into;
    const Tools::Alias alias(Files::text(path), t.from);
    Files::Unfinished  work{target + '/' + Files::hiddenName()};
    t.in   = alias.path();
    t.work = Files::text(work.path);
    if (::mkdir(work.path, 0700))
        throw Files::trouble(target, errno);

    const auto freeIn = [&](const QString& wanted, bool folder) { return target + '/' + Files::bytes(Names::free(wanted, folder, [&](const QString& at) { return Files::look(target + '/' + Files::bytes(at)); })); };
    if (::mkdir(Files::bytes(t.step()), 0700))
        throw Files::trouble(target, errno);
    if (most > 0) {
        t.to = Fit::ending(t.from);
        Fit::make(t.from, t.in, t.out(), t.step(), most, name, watch);
        const auto to = freeIn(t.title + " smaller." + t.to, false);
        Files::rename(Files::bytes(t.out()), to);
        return {to};
    }

    constexpr qint64 WHOLE = 1000000;                          // of one file; the queue adds them up
    const auto       calls = plan(t);
    const double     plays = QStringList{"ffmpeg", "dynos-render"}.contains(calls.first().tool) ? seconds(t.in, watch) : 0;
    watch.total            = WHOLE * qMax<qint64>(1, watch.count);
    watch.done             = WHOLE * watch.items;
    for (const auto& call : calls)
        Tools::run(call, watch, [&](const QByteArray& line) {
            if (plays > 0 && line.startsWith("out_time_us="))
                watch.done = WHOLE * watch.items + qint64(WHOLE * qBound(0.0, line.mid(12).toDouble() / 1e6 / plays, 1.0));
        });
    if (t.from == "pdf" && t.to == "txt")
        readPages(t, name, watch);

    QStringList made;                                          // hidden ones are ours: a profile, a step between
    for (const auto& file : Files::names(work.path))
        if (!file.startsWith('.'))
            made << Files::text(file);
    if (made.isEmpty())
        throw Trouble{QStringLiteral("%1 has made nothing out of “%2”.").arg(calls.last().tool, name)};
    std::sort(made.begin(), made.end(), [](const auto& a, const auto& b) { return Names::sortKey(a) < Names::sortKey(b); });
    if (made.size() == 1) {
        const auto to = freeIn(t.title + '.' + t.to, false);
        Files::rename(work.path + '/' + Files::bytes(made.first()), to);
        return {to};
    }
    // The pages of a PDF and the sheets of a table come in a folder: "out-3.png" is "Title 3.png", "in-Costs.csv" is "Title Costs.csv".
    const auto to = freeIn(t.title, true);
    for (const auto* ours : {"/.profile", "/.step"})
        if (Files::look(work.path + ours))
            Files::remove(work.path + ours, watch);
    for (const auto& file : made)
        Files::rename(work.path + '/' + Files::bytes(file), work.path + '/' + Files::bytes(t.title + ' ' + file.mid(file.indexOf('-') + 1)));
    ::chmod(work.path, 0755);
    Files::rename(work.path, to);
    work.path.clear();
    return {to};
}

Convert::Bytes Convert::bind(const QList<Bytes>& paths, const Bytes& into, Watch& watch) {
    if (paths.isEmpty())
        return {};
    if (const auto missing = Tools::missing({"magick", "qpdf"}); !missing.isEmpty())
        throw Trouble{missing};
    const auto        target = into.isEmpty() ? Files::parent(paths.first()) : into;
    Files::Unfinished work{target + '/' + Files::hiddenName()};
    if (::mkdir(work.path, 0700))
        throw Files::trouble(target, errno);
    // The longer side of a picture becomes that of a sheet of A4, and what is finer than a printer shows is left out.
    constexpr double SHEET = 11.69;                            // inches
    constexpr int    DOTS  = 300;
    const auto       side  = QString::number(int(SHEET * DOTS));
    QStringList      pages;
    watch.count = int(paths.size()) + 1;                       // and putting them together
    for (const auto& path : paths) {
        watch.pass();
        watch.at(Files::text(Files::name(path)));
        const auto from = formOf(QMimeDatabase().mimeTypeForFile(Files::text(path)).name());
        if (!binds(from))
            throw Trouble{QStringLiteral("“%1” cannot be a page of a PDF.").arg(Files::text(Files::name(path)))};
        const Tools::Alias alias(Files::text(path), from);
        const auto         page = Files::text(work.path) + QStringLiteral("/%1.pdf").arg(pages.size());
        if (from == "pdf")
            Tools::run({"qpdf", {alias.path(), page}}, watch);
        else
            Tools::run({"magick", {alias.path() + "[0]", "-auto-orient", "-background", "white", "-alpha", "remove", "-resize", side + 'x' + side + '>', "-units", "PixelsPerInch", "-density", QStringLiteral("%[fx:max(w,h)/%1]").arg(SHEET), "-compress", "jpeg", "-quality", "88", page}}, watch);
        pages << page;
        ++watch.items;
    }
    const auto all = Files::text(work.path) + "/all.pdf";
    Tools::run({"qpdf", QStringList{"--empty", "--pages"} + pages + QStringList{"--", all}}, watch);
    const auto first = Files::text(Files::name(paths.first()));
    const auto title = first.left(Names::ending(first)) + (paths.size() > 1 ? QStringLiteral(" and %1 more").arg(paths.size() - 1) : QString());
    const auto to    = target + '/' + Files::bytes(Names::free(title + ".pdf", false, [&](const QString& at) { return Files::look(target + '/' + Files::bytes(at)); }));
    Files::rename(Files::bytes(all), to);
    ++watch.items;
    return to;
}
