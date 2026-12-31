// A page or a picture as it is now: where it came from and what was done to it. Leaves are plain values: the past of a document
// is a list of old states, and two states share all that is the same in them.
#pragma once
#include "core/Binder.hpp"
#include "core/Mark.hpp"
#include "core/Pdf.hpp"
#include "core/Picture.hpp"
#include "core/Recipe.hpp"
#include "core/Safe.hpp"
#include "core/Words.hpp"

#include <QMutex>
#include <atomic>
#include <memory>

// A file that was opened. A PDF is held in memory; a picture is read when it is needed, for there may be a thousand of them.
struct Source {
    const quint64       serial = next();
    QString             path, name;                            // no path: it came from the clipboard or was made here
    QByteArray          password;
    PdfPtr              pdf;
    QList<Binder::Note> notes;
    Picture::Info       info;
    Safe::Stamp         stamp;
    bool   picture() const { return !pdf; }
    QByteArray bytes() const;                                  // of the original, even after the file was written over. Throws Trouble
    QByteArray head() const;                                   // only the beginning, where a picture tells about itself; empty if there is none
    void       hold(const QByteArray& b);                      // from now on these are the original's bytes, whatever happens to the file

  private:
    static quint64 next() { static std::atomic<quint64> n = 0; return ++n; }
    mutable QMutex m_lock;
    QByteArray     m_bytes;
};
using SourcePtr = std::shared_ptr<Source>;

struct Leaf {
    quint64       id = 0, rev = 0;                             // rev: a new number for every change
    SourcePtr     source;                                      // none: a blank page
    int           page = -1;
    QSizeF        size;                                        // the space of the marks: points of the page, or pixels of the picture as it is after the recipe
    int           turn = 0;                                    // of a page; pictures are turned by their recipe
    QRectF        crop;
    Recipe        recipe;
    QList<Mark>   marks;
    QStringList   gone;                                        // notes of other programs that were taken away or taken over
    QList<QRectF> goneAt;
    WordsPtr      read;                                        // what was read from the picture and goes into the file
    int           forget = 0;                                  // 1: the place, 2: all that a camera wrote

    bool       picture() const { return source && source->picture(); }
    QTransform shown() const;                                  // from the space of the marks to what one sees
    QSizeF     seen() const { return shown().mapRect(QRectF(QPointF(), crop.isEmpty() ? size : crop.size()).translated(crop.topLeft())).size(); }
    bool       has(Mark::Kind k) const { for (const auto& m : marks) if (m.kind == k) return true; return false; }
    const Mark* mark(quint64 id) const { for (const auto& m : marks) if (m.id == id) return &m; return nullptr; }
};

// What is on every page: numbers and a watermark
struct Prints {
    bool    numbers = false;
    QString place = "bottom", form = "%1", font = "Inter";     // place: bottom, top, bottom-outer, top-outer, ...; form: "%1", "%1 / %2", "Page %1 of %2"
    int     first = 1, skip = 0;                               // the number of the first page that has one; how many have none
    double  size = 10;
    QString water;                                             // empty: none
    QColor  colour = QColor("#8e8e93");
    double  strength = 0.25, turn = -45, waterSize = 0;        // 0: as wide as the page allows
    bool    any() const { return numbers || !water.isEmpty(); }
    bool    operator==(const Prints&) const = default;
    QList<Mark> on(const QSizeF& page, int index, int count) const; // in the space of the page as it is seen
};

struct State {
    quint64                                 version = 0;
    QList<Leaf>                             leaves;
    SourcePtr                               main;              // of a PDF: the file that is saved. All else in it goes along
    QHash<Source*, QHash<QString, QVariant>> fields;
    Prints                                  prints;
    bool                                    tells = false, forgets = false;
    QString                                 title, author, subject, keywords;
    int                                     locking = 0;       // Binder::Order::Keep, Remove, Set
    Binder::Lock                            lock;
};
