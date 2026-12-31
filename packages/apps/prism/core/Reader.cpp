#include "Reader.hpp"
#include "Develop.hpp"

#include <QDir>
#include <QMutex>
#include <QPainter>
#include <algorithm>
#include <memory>
#include <tesseract/baseapi.h>
#include <tesseract/ocrclass.h>
#include <tesseract/resultiterator.h>

namespace {
    QMutex lock;
    // Never taken down when the program ends: Tesseract's own locks are gone by then.
    auto&  api = *new std::unique_ptr<tesseract::TessBaseAPI>;
    QString folder() {
        if (const auto own = qEnvironmentVariable("TESSDATA_PREFIX"); !own.isEmpty())
            return own;
        for (const auto* f : {"/usr/share/tessdata", "/usr/share/tesseract-ocr/5/tessdata"})
            if (QDir(f).exists()) return f;
        return {};
    }
    struct Watch { const std::function<bool()>* stop; const std::function<void(double)>* progress; };
}

QStringList Reader::languages() {
    QStringList all;
    for (const auto& f : QDir(folder()).entryList({"*.traineddata"}, QDir::Files))
        if (const auto name = f.chopped(12); name != "osd" && name != "equ")
            all << name;
    return all;
}
bool Reader::ready() { return !languages().isEmpty(); }
void Reader::rest() {
    const QMutexLocker held(&lock);
    api.reset();
}

Words Reader::read(const QImage& given, double scale, const std::function<bool()>& stop, const std::function<void(double)>& progress) {
    const QMutexLocker held(&lock);
    if (given.isNull() || (stop && stop()))
        return {};
    if (!api) {
        const auto names = languages();
        if (names.isEmpty())
            return {};
        api = std::make_unique<tesseract::TessBaseAPI>();
        if (api->Init(folder().toLocal8Bit().constData(), names.join('+').toLatin1().constData(), tesseract::OEM_LSTM_ONLY) != 0) {
            api.reset();
            return {};
        }
        api->SetVariable("debug_file", "/dev/null");
    }
    // It was taught with letters about thirty pixels high: a screenshot has half of that, a camera many times more.
    auto         image = given;
    const double side  = std::max(image.width(), image.height());
    const double by    = side < 1000 ? 3 : side < 2200 ? 2 : side > 5000 ? 5000 / side : 1;
    if (by != 1)
        image = Develop::scaled(image, QSize(std::max(1, int(image.width() * by)), std::max(1, int(image.height() * by))), stop);
    if (image.isNull())
        return {};
    if (image.hasAlphaChannel()) {                             // black on nothing is nothing to it
        QImage paper(image.size(), QImage::Format_RGB32);
        paper.fill(Qt::white);
        QPainter(&paper).drawImage(0, 0, image);
        image = paper;
    }
    const auto grey = image.convertToFormat(QImage::Format_Grayscale8);
    const double unit = 1 / (scale * by);
    QList<Words::Word> all;
    const auto run = [&](tesseract::PageSegMode mode) {
        api->SetPageSegMode(mode);
        api->SetImage(grey.constBits(), grey.width(), grey.height(), 1, int(grey.bytesPerLine()));
        api->SetSourceResolution(300);
        tesseract::ETEXT_DESC watch;
        Watch                 w{&stop, &progress};
        watch.cancel_this       = &w;
        watch.cancel            = [](void* p, int) { const auto* s = static_cast<Watch*>(p)->stop; return *s && (*s)(); };
        watch.progress_callback2 = [](tesseract::ETEXT_DESC* e, int, int, int, int) { const auto* p = static_cast<Watch*>(e->cancel_this)->progress; if (*p) (*p)(e->progress / 100.); return false; };
        if (api->Recognize(&watch) != 0 || (stop && stop()))
            return;
        const std::unique_ptr<tesseract::ResultIterator> it(api->GetIterator());
        if (!it)
            return;
        const auto box = [&](tesseract::PageIteratorLevel level) { int l = 0, t = 0, r = 0, b = 0; it->BoundingBox(level, &l, &t, &r, &b); return QRectF(QPointF(l, t) * unit, QPointF(r, b) * unit); };
        do {
            const std::unique_ptr<char[]> text(it->GetUTF8Text(tesseract::RIL_WORD));
            const double                  sure = it->Confidence(tesseract::RIL_WORD) / 100;
            Words::Word                   word;
            word.text = text ? QString::fromUtf8(text.get()).trimmed() : QString();
            if (word.text.isEmpty() || sure < 0.3)
                continue;
            word.box  = box(tesseract::RIL_WORD);
            word.sure = sure;
            // Words of a line stand on one height, or a selection would go up and down.
            const auto line = box(tesseract::RIL_TEXTLINE);
            if (line.height() > 0 && line.height() < word.box.height() * 2.5) {
                word.box.setTop(line.top());
                word.box.setBottom(line.bottom());
            }
            word.space = !it->IsAtFinalElement(tesseract::RIL_TEXTLINE, tesseract::RIL_WORD);
            do {
                const std::unique_ptr<char[]> letter(it->GetUTF8Text(tesseract::RIL_SYMBOL));
                auto                          at = box(tesseract::RIL_SYMBOL);
                at.setTop(word.box.top());
                at.setBottom(word.box.bottom());
                const auto n = letter ? QString::fromUtf8(letter.get()).size() : 0;
                for (qsizetype i = 0; i < n; ++i)
                    word.letters << QRectF(at.left() + at.width() * double(i) / double(n), at.top(), at.width() / double(n), at.height());
                if (it->IsAtFinalElement(tesseract::RIL_WORD, tesseract::RIL_SYMBOL))
                    break;
            } while (it->Next(tesseract::RIL_SYMBOL));
            if (word.letters.size() != word.text.size())
                word.letters.clear();
            all << word;
        } while (it->Next(tesseract::RIL_WORD));
    };
    run(tesseract::PSM_AUTO);
    if (all.isEmpty() && !(stop && stop()))                    // a sign in a photograph is no page
        run(tesseract::PSM_SPARSE_TEXT);
    api->Clear();
    return stop && stop() ? Words() : Words(std::move(all));
}
