// Paper: which printers there are, how the pages lie on it, and what it will look like.
#pragma once
#include "Folio.hpp"
#include "core/Printer.hpp"

#include <QObject>
#include <memory>

class Printing : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList printers READ printers NOTIFY changed)
    Q_PROPERTY(bool looking READ looking NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(Folio* sheets READ sheets NOTIFY changed)       // the paper as it will come out
    Q_PROPERTY(QString trouble READ trouble NOTIFY changed)

  public:
    explicit Printing(std::unique_ptr<Printers> printers = Printers::cups(), QObject* parent = nullptr);
    ~Printing() override;
    QVariantList printers() const;
    bool         looking() const { return m_finder.running() || m_asker.running(); }
    bool         busy() const { return m_maker.running() || m_sender.running(); }
    Folio*       sheets() const { return m_sheets.get(); }
    QString      trouble() const { return m_trouble; }
    Q_INVOKABLE void find();
    Q_INVOKABLE void about(const QString& id);                 // its paper: some printers have to be asked
    // how: { leaves, per: 1|2|4|6|9|16, fit: "fit"|"actual"|"fill", wide, high (of the paper, in points), margin, frames, lies: "auto"|"upright"|"sideways", marks }
    Q_INVOKABLE void prepare(Folio* folio, const QVariantMap& how);
    Q_INVOKABLE void print(const QVariantMap& job);            // { printer, media, copies, colour, sides: "one"|"long"|"short", collate, title }
    Q_INVOKABLE void done();                                   // the sheet is closed: nothing is kept
    static QList<QList<Binder::Place>> lay(const QList<QSizeF>& pages, QSizeF& paper, double margin, int per, const QString& fit, const QString& lies);

  signals:
    void changed();
    void printed(int number);

  private:
    std::shared_ptr<Printers> m_printers;
    QList<PrinterFacts>       m_all;
    std::unique_ptr<Folio>    m_sheets;
    QString                   m_trouble;
    QByteArray                m_pdf;
    Work                      m_finder, m_asker, m_maker, m_sender;
    std::function<void()>     m_next;
};
