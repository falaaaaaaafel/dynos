// There is one Photon. A second start hands over what it should open, and D-Bus can start it to record, or to stop.
#pragma once
#include <QObject>
#include <QStringList>

class Photon;

class Instance : public QObject {                              // org.dynos.Photon
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.dynos.Photon")
  public:
    explicit Instance(Photon& photon);

  public slots:
    void Open(const QStringList& what);                        // none: an empty window
    void Record(const QString& kind);                          // film, sound, screen
    void StopRecording();

  private:
    Photon& m_photon;
};

namespace Bus {
    // What the command line says: --record KIND, --stop, and what shall be opened.
    struct Orders { QString record; bool stop = false; QStringList open; };
    Orders orders(const QStringList& given);
    bool   handedOver(const Orders& orders);                   // another Photon runs and has taken it over
    void   serve(Photon& photon);
}
