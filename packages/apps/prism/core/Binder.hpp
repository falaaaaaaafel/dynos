// Puts a PDF together: from pages of other files, pictures and blank sheets, with marks as annotations that other programs can read.
// All of qpdf is behind this. The first source is the one that is saved: its contents, forms and attachments stay what they are.
#pragma once
#include "Mark.hpp"
#include "Plate.hpp"
#include "Safe.hpp"
#include "Words.hpp"

#include <QSet>
#include <functional>
#include <optional>

namespace Binder {
    using Stop = std::function<bool()>;
    using Progress = std::function<void(double)>;

    struct Note {                                              // an annotation that is in a file
        QString   ref;                                         // "page:place"
        int       page = 0;
        QString   kind, text, author;                          // as in PDF: "Highlight"
        QRectF    box;                                         // as the page is seen, y down
        QDateTime when;
        QColor    colour;
        bool      ours = false;                                // Prism made it, and `mark` is all of it
        std::optional<Mark> mark;                              // what it would be here; none: it can only be shown and taken away
    };
    QList<Note> notes(const QByteArray& pdf, const QByteArray& password, const Stop& stop = {});

    struct Source { QByteArray bytes, password; };
    struct Sheet {
        int         source = -1, page = -1;                    // -1: a blank page, or `image`
        QSizeF      size;                                      // before it is turned: the space of the marks
        int         turn = 0;                                  // more quarters, clockwise
        QRectF      crop;                                      // empty: all of it
        QStringList gone;                                      // refs of notes that go
        QList<Mark> marks, burnt;                              // on the page, and part of it
        QImage      image;                                     // instead of all that was on the page: a scan, or what is left after a redaction
        QByteArray  jpeg;                                      // the same as it came from its file; saves coding it twice
        QRectF      imageAt;                                   // empty: the whole page
        bool        sealed = false;                            // redacted: nothing of the old page may stay
        QList<QRectF> seals;                                   // where; notes and links that touch one go too
        WordsPtr    words;                                     // put under the page, unseen
    };
    struct Lock { bool set = false; QString open, owner; bool print = true, copy = true, change = true; };
    struct Order {
        QList<Source> sources;
        QList<Sheet>  sheets;
        bool          tells = false;                           // the four below replace what the file says about itself
        QString       title, author, subject, keywords;
        bool          forgets = false;                         // no word on who made it, when and with what
        enum { Keep, Remove, Set } locking = Keep;
        Lock          lock;
        bool          squeeze = false;                         // pictures in it are coded again
        int           dpi = 150, quality = 70;
        std::function<QImage(int sheet, const QRectF& area, double scale)> below; // what is seen under a mark
    };
    void write(const Order& order, const QString& path, const Progress& progress = {}, const Stop& stop = {});
    QByteArray write(const Order& order, const Progress& progress = {}, const Stop& stop = {});

    // Several pages on each sheet of paper, for the printer. `cells`: where, in points of the paper, y down.
    struct Place { int page; QRectF cell; };
    QByteArray impose(const QByteArray& pdf, const QByteArray& password, const QSizeF& paper, const QList<QList<Place>>& sheets, bool frames, const Stop& stop = {});

    bool holds(const QByteArray& pdf, const QByteArray& password, const QByteArray& what); // in any stream or string of it. For the tests of redaction.
}
