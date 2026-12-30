// Everything about one file that has to be looked up: for Quick Look and for the Info panel. All of it comes later.
#pragma once
#include "Entry.hpp"
#include "Search.hpp"
#include "../core/Watch.hpp"
#include <QObject>
#include <QTimer>
#include <memory>

class Details : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString path MEMBER m_path NOTIFY changed)
    Q_PROPERTY(QVariantMap entry MEMBER m_entry NOTIFY changed)
    Q_PROPERTY(QString view MEMBER m_view NOTIFY changed)      // how to show it: image moving text pages sound video folder archive none
    Q_PROPERTY(QVariantList facts MEMBER m_facts NOTIFY changed) // [{ label, value }]
    Q_PROPERTY(QString text MEMBER m_text NOTIFY changed)      // of a text file, coloured if it is code
    Q_PROPERTY(bool coloured MEMBER m_coloured NOTIFY changed)
    Q_PROPERTY(int pages MEMBER m_pages NOTIFY changed)
    Q_PROPERTY(double ratio MEMBER m_ratio NOTIFY changed)     // width by height of the picture; 0: unknown
    Q_PROPERTY(QStringList inside MEMBER m_inside NOTIFY changed) // of an archive
    Q_PROPERTY(QString picture MEMBER m_picture NOTIFY changed) // where Image gets it from
    Q_PROPERTY(QString sizeText MEMBER m_sizeText NOTIFY changed) // of a folder it grows while it is counted
    Q_PROPERTY(QVariantMap sums MEMBER m_sums NOTIFY changed)  // { "SHA-256": "…" }
    Q_PROPERTY(bool busy MEMBER m_busy NOTIFY changed)
    Q_PROPERTY(int mode MEMBER m_mode NOTIFY changed)          // permissions; -1: a link
    Q_PROPERTY(QString owner MEMBER m_owner NOTIFY changed)

  public:
    explicit Details(QObject* parent = nullptr);
    ~Details() override { stop(); }
    Q_INVOKABLE void open(const QString& path, bool dark, bool content = true); // content: also what is in it
    Q_INVOKABLE void add(const QString& sum);                  // "MD5", "SHA-1", "SHA-256"
    Q_INVOKABLE void close();

    struct Known {                                             // what the background finds out
        QString      view = "none", text, picture;
        QVariantList facts;
        QStringList  inside;
        bool         coloured = false;
        int          pages = 0;
        double       ratio = 0;
    };
    static Known        learn(const Entry& e, bool dark, bool content, Watch& watch);
    static QVariantList media(const QByteArray& json, double* ratio = nullptr); // what ffprobe says, in words

  signals:
    void changed();

  private:
    void stop();

    QString                m_path, m_view = "none", m_text, m_picture, m_sizeText, m_owner;
    QVariantMap            m_entry, m_sums;
    QVariantList           m_facts;
    QStringList            m_inside;
    bool                   m_coloured = false, m_busy = false;
    int                    m_pages = 0, m_mode = -1;
    double                 m_ratio = 0;
    std::shared_ptr<Watch> m_watch;
    QTimer                 m_count;
};
