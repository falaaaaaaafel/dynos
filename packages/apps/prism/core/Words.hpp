// The words on a page and where they are, in reading order: from a PDF, or read from a picture. A place in the text is a number,
// counting every letter and the gaps between words, so that a selection is just two numbers and follows columns as a reader does.
#pragma once
#include <QList>
#include <QMetaType>
#include <QRectF>
#include <QString>
#include <memory>

class Words {
  public:
    struct Word {
        QString       text;
        QRectF        box;                                     // in the space of the page, y downwards
        QList<QRectF> letters;                                 // one for each QChar, or none: then the box is shared out evenly
        bool          space = true;                            // a gap follows
        double        sure  = 1;                               // how sure the reader was, 0..1
    };
    struct Hit {
        int     from = 0, count = 0;
        QString before, text, after;                           // a few words around it
    };
    struct Rules {
        bool caseMatters = false, accentsMatter = false, wholeWords = false;
    };

    Words() = default;
    explicit Words(QList<Word> words);
    static QList<Word> inColumns(QList<Word> words);           // columns of prose one after the other; where there are none the order stays
    bool               empty() const { return m_words.isEmpty(); }
    int                size() const { return int(m_text.size()); }
    const QString&     text() const { return m_text; }
    const QList<Word>& words() const { return m_words; }

    int           at(const QPointF& p, bool near = true) const;  // the place next to p; -1: no word there, and `near` is off
    bool          over(const QPointF& p) const;                  // p is on a word, or as good as
    QString       between(int from, int to) const;               // lines as they stand, words broken at a line's end put together
    QList<QRectF> marks(int from, int to) const;                 // one box for each piece of a line
    std::pair<int, int> word(int at) const;
    std::pair<int, int> line(int at) const;
    std::pair<int, int> paragraph(int at) const;
    QList<Hit>    find(const QString& what, const Rules& rules, int most = 1000) const;
    static QList<Hit> search(const QString& text, const QString& what, const Rules& rules, int most = 1000); // in the text() of a page
    QString       inside(const QRectF& area) const;              // what a box drawn around it takes, columns or not
    QList<QRectF> marksInside(const QRectF& area) const;
    Words         without(const QList<QRectF>& areas) const;     // words that touch none of these
    Words         moved(const class QTransform& by) const;

  private:
    struct Place { int word, letter; };
    QRectF      letter(int at) const;
    bool        sameLine(int a, int b) const;                    // of two words
    static QString plain(const QString& s, bool caseMatters, bool accentsMatter);

    QList<Word> m_words;
    QString     m_text;                                          // letters, ' ' and '\n'
    QList<int>  m_starts;                                        // of each word in m_text
    QList<int>  m_owner;                                         // of each letter; -1 for gaps
};
using WordsPtr = std::shared_ptr<const Words>;
Q_DECLARE_METATYPE(WordsPtr)
