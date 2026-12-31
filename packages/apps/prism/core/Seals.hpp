// Signatures. They stay on this computer, in one file that is encrypted with a key which the keyring of the desktop keeps.
#pragma once
#include <QImage>
#include <QList>
#include <QPolygonF>
#include <QString>
#include <functional>
#include <optional>

struct Signature {
    QString   id, name;
    QPolygonF points;                                          // as drawn, in a box from 0 to 1; (-1, -1) between two strokes
    double    wide = 3;                                        // its width when it is 1 high
    QImage    image;                                           // or from paper
};

// A stream of numbers from HMAC-SHA-256 with a counter hides the bytes, and a second HMAC over all of it shows if one was changed
// (encrypt, then authenticate). Two keys are made of the one that is given; each file has its own random beginning.
namespace Cipher {
    QByteArray                closed(const QByteArray& plain, const QByteArray& key);
    std::optional<QByteArray> opened(const QByteArray& closed, const QByteArray& key); // none: another key, or not what was written
    QByteArray                freshKey();
}

// The keyring: org.freedesktop.secrets on the session bus. None: nobody answers there, or it is locked.
std::optional<QByteArray> keyOfTheKeyring();

class Seals {
  public:
    using Key = std::function<std::optional<QByteArray>()>;
    explicit Seals(QString file, Key key = keyOfTheKeyring);
    const QList<Signature>& all();                             // reads the file when it is first asked for
    void add(Signature s);
    void remove(const QString& id);
    enum State { Encrypted, Open, Shut };                      // Shut: there is a file, but the key does not fit or is not to be had
    State state();

  private:
    void load();
    void save();
    QString                   m_file;
    Key                       m_ask;
    std::optional<QByteArray> m_key;
    QList<Signature>          m_all;
    bool                      m_loaded = false, m_shut = false;
};
