// A PDF to look at: its pages, words, links, contents, fields. All of poppler is behind this. Pages count from 0, lengths are points,
// y goes down from the upper left corner as the page is meant to be seen. Everything may be asked from any thread; one at a time is served.
#pragma once
#include "Words.hpp"

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QImage>
#include <QMutex>
#include <QSet>
#include <QSizeF>
#include <QVariant>
#include <functional>
#include <memory>

class Pdf {
  public:
    enum Answer { Fine, NeedsPassword, WrongPassword, Broken };
    struct Link {
        QRectF  area;
        int     page = -1;                                     // within the file
        double  y    = 0;                                      // how far down on it
        QString url;                                           // http, https, mailto. Nothing else is followed, and programs are never started
    };
    struct Heading { QString title; int page = -1; double y = 0; int depth = 0; bool open = false; };
    struct Field {
        enum Kind { Text, Tick, Radio, Choice, Button, Signature };
        int         id = 0;
        Kind        kind = Text;
        QRectF      box;
        QString     name, label;                               // full name; what it says about itself
        QVariant    value;                                     // text, on or off, the chosen ones (list of numbers) or the text of an editable choice
        QStringList choices;
        bool        fixed = false, lines = false, secret = false, editable = false, several = false;
        int         most  = 0;                                 // letters; 0: as many as one likes
        double      size  = 0;                                 // of the letters; 0: as fits
        int         align = 0;
    };
    struct Font { QString name, type; bool embedded = false; };
    struct Facts {
        QString   title, author, subject, keywords, creator, producer, version;
        QDateTime made, changed;
        bool      encrypted = false, signed_ = false, form = false, xfa = false, attachments = false, scripts = false, tagged = false;
        bool      print = true, copy = true, change = true, notes = true, fill = true, assemble = true;
    };
    struct Attached { QString name, about; qint64 size = 0; QByteArray bytes; };
    using Stop = std::function<bool()>;

    static std::shared_ptr<Pdf> open(const QByteArray& bytes, const QByteArray& password, Answer* answer);
    ~Pdf();

    const QByteArray& bytes() const { return m_bytes; }
    const QByteArray& password() const { return m_password; }
    int     pages() const { return int(m_sizes.size()); }
    QSizeF  size(int page) const { return m_sizes.value(page); }
    QString label(int page) const { return m_labels.value(page); }

    // `area` of the page with `scale` pixels to a point. `hidden`: annotations that are not drawn, by the numbers of their places (see Binder::notes).
    QImage   render(int page, double scale, const QRectF& area = {}, const QList<QRectF>& hidden = {}, const Stop& stop = {});
    void     ahead(int page);                                  // reads words, links and fields before somebody asks
    WordsPtr words(int page);
    QString  text(int page);                                   // of the words; kept for every page that was read, so that a second search is quick
    QList<Link>    links(int page);
    QList<Heading> outline();
    QList<Field>   fields(int page);
    bool           hasFields() const { return m_facts.form; }
    bool           set(int page, int id, const QVariant& value);
    QHash<QString, QVariant> values() const;                   // what was filled in here, by "page/id"
    void           restore(const QHash<QString, QVariant>& values); // exactly that and nothing else
    QByteArray     filled();                                   // the file with what was filled in
    const Facts&   facts() const { return m_facts; }
    QList<Font>    fonts(const Stop& stop = {});
    QList<Attached> attached();

  private:
    Pdf() = default;
    void hide(int page, const QList<QRectF>& hidden);
    struct Inside;
    Inside* reader();                                          // under m_reading
    std::unique_ptr<Inside>  d, m_reader;                      // one draws; the other reads words and links, so that the window never waits for a drawing
    QByteArray               m_bytes, m_password;
    QList<QSizeF>            m_sizes;
    QStringList              m_labels;
    Facts                    m_facts;
    mutable QRecursiveMutex  m_lock, m_reading;
    mutable QMutex           m_known;                          // for the six below
    QHash<int, QList<Link>>  m_links;
    QHash<int, QString>      m_texts;
    qsizetype                m_letters = 0;
    QHash<int, QList<Field>> m_fields;
    QHash<QString, QVariant> m_values, m_first;                // now; and before anything was filled in
    QHash<int, WordsPtr>     m_words;
    int                      m_filled = 0;                     // how often something was filled in
};
using PdfPtr = std::shared_ptr<Pdf>;
