// The app itself: opens files, remembers them, and does what goes beyond one document. QML sees it as `prism`.
#pragma once
#include "Chooser.hpp"
#include "Printing.hpp"
#include "core/Seals.hpp"

#include <QObject>
#include <QTemporaryDir>
#include <QUrl>

class Prism : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList recents READ recents NOTIFY recentsChanged) // [{ path, name, place }], the newest first
    Q_PROPERTY(QVariantList signatures READ signatures NOTIFY signaturesChanged) // [{ id, name, points, wide, ratio, image }]
    Q_PROPERTY(QString seals READ seals NOTIFY signaturesChanged) // "encrypted", "open", "shut"
    Q_PROPERTY(Chooser* chooser READ chooser CONSTANT)
    Q_PROPERTY(Printing* printing READ printing CONSTANT)
    Q_PROPERTY(QVariantList formats READ formats CONSTANT)     // [{ id, name, ending, quality, clear }]
    Q_PROPERTY(QVariantList stamps READ stamps CONSTANT)
    Q_PROPERTY(QVariantList ticks READ ticks CONSTANT)
    Q_PROPERTY(bool opening READ opening NOTIFY openingChanged)
    Q_PROPERTY(bool reads READ reads CONSTANT)                 // text from pictures

  public:
    struct Homes { QString data, cache; };                     // where its files are; the tests have others
    explicit Prism(Homes homes = {}, Seals::Key key = keyOfTheKeyring, std::unique_ptr<Printers> printers = Printers::cups(), QObject* parent = nullptr);
    ~Prism() override;

    QVariantList recents() const;
    QVariantList signatures();
    QString      seals();
    Chooser*     chooser() { return &m_chooser; }
    Printing*    printing() { return &m_printing; }
    QVariantList formats() const;
    QVariantList stamps() const;
    QVariantList ticks() const;
    bool         opening() const { return m_opening > 0; }
    bool         reads() const;

    // Every PDF becomes a document of its own; pictures that are opened together, and all in a folder, become one. The answers carry the number.
    Q_INVOKABLE int    open(const QVariantList& urls, const QString& password = {});
    Q_INVOKABLE Folio* blank(double wide, double high);
    Q_INVOKABLE Folio* pasted();                               // what is on the clipboard, as a picture of its own; null: nothing that fits
    Q_INVOKABLE void   close(Folio* folio);
    Q_INVOKABLE QStringList around(const QString& path) const; // the other pictures in its folder, itself too

    Q_INVOKABLE void show(const QString& path);                // in Vault
    Q_INVOKABLE void openWith(const QString& path);
    Q_INVOKABLE bool toBin(const QString& path);
    Q_INVOKABLE void copyFile(const QString& path);
    Q_INVOKABLE void copyPicture(Folio* folio, double leaf, const QRectF& area = {}); // as it is seen; empty: all of it
    Q_INVOKABLE void copyArea(Folio* folio, const QVariantMap& area); // what is chosen of a picture, see-through around it
    Q_INVOKABLE QUrl dragged(Folio* folio, const QVariantList& leaves); // a file that can be let go in another app
    Q_INVOKABLE QString suggested(Folio* folio, const QString& ending) const; // a path for the dialog
    Q_INVOKABLE bool   exists(const QString& path) const;
    Q_INVOKABLE double weight(const QString& path) const;      // bytes

    Q_INVOKABLE QVariantMap place(const QString& path) const;  // { index, y, zoom, view, bookmarks: [{ index, name }], ... }
    Q_INVOKABLE void        keepPlace(const QString& path, const QVariantMap& place);
    Q_INVOKABLE void        forgetAll();                       // recents, places, originals
    Q_INVOKABLE double      kept() const;                      // bytes of the originals

    Q_INVOKABLE QString addSignature(const QVariantList& strokes); // as drawn: [[x, y, ...], ...]
    Q_INVOKABLE void    signatureFrom(const QUrl& picture);    // of paper; answers with signaturesChanged or failed
    Q_INVOKABLE void    removeSignature(const QString& id);

    Q_INVOKABLE QVariantMap colour(const QColor& c) const;     // all the ways to write it
    Q_INVOKABLE double      contrast(const QColor& a, const QColor& b) const;
    Q_INVOKABLE QColor      ofWavelength(double nm) const;
    Q_INVOKABLE void        pickScreen();                      // answers with screenPicked()

  signals:
    void recentsChanged();
    void signaturesChanged();
    void openingChanged();
    void opened(int ticket, Folio* folio);
    void locked(int ticket, const QString& path, bool wrong);
    void failed(int ticket, const QString& name, const QString& why);
    void finished(int ticket);
    void screenPicked(const QColor& colour);
    void wanted(const QVariantList& urls, bool marks);         // another start of Prism hands over what it was given

  private:
    void copied(std::function<QImage()> make);
    void remember(const QString& path);
    void load();
    void store();
    QString                    m_data;
    std::shared_ptr<Originals> m_originals;
    Seals                      m_seals;
    Chooser                    m_chooser;
    Printing                   m_printing;
    QTemporaryDir              m_drags;
    QStringList                m_recents;
    QVariantMap                m_places;
    int                        m_ticket = 0, m_opening = 0;
};

namespace Bus {                                                // one Prism for all windows
    bool handedOver(const QStringList& given, bool marks);     // another one runs and took them
    void serve(Prism& prism);
    QStringList absolute(const QStringList& given);
}
