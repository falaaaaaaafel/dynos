// Printers, as CUPS knows them. All of it waits for others, so it is called from a thread that may wait.
#pragma once
#include <QByteArray>
#include <QList>
#include <QMetaType>
#include <QSizeF>
#include <QString>
#include <memory>

struct Media { QString id, name; QSizeF size; double margin = 0; }; // points; the largest margin of the four
struct PrinterFacts {
    QString      id, name, place;
    bool         usual = false;                                // the default one
    bool         colour = true, bothSides = false;
    QList<Media> media;
    QString      medium;                                       // the one it has in
    QString      trouble;                                      // paused, out of paper
};
struct PrintJob {
    QString printer, title, media;
    int     copies = 1;
    bool    colour = true, collate = true;
    enum { One, LongEdge, ShortEdge } sides = One;
};

class Printers {                                               // the tests have one that prints nothing
  public:
    virtual ~Printers() = default;
    virtual QList<PrinterFacts> all() = 0;
    virtual void                facts(PrinterFacts& printer) = 0; // the rest of them: may have to ask the printer itself
    virtual int                 print(const PrintJob& job, const QByteArray& pdf) = 0; // its number; throws Trouble
    static std::unique_ptr<Printers> cups();
    static QString mediaName(const QString& id, const QSizeF& points); // "iso_a4_210x297mm" is A4
};
Q_DECLARE_METATYPE(PrinterFacts)
