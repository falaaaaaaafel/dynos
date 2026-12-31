// What the windows of an app hold — folders, tabs, documents — written down while they are open, so that it is there again after a
// restart. The desktop opens the windows and knows their places (shell/desktop/Reopen.qml); what is in them only the app knows.
// It is written a second after it changed, and gone when the app is quit while the session goes on.
#pragma once
#include <QByteArray>
#include <QObject>
#include <QTimer>
#include <QVariantList>

class Held : public QObject {
    Q_OBJECT
  public:
    explicit Held(QObject* parent = nullptr);
    ~Held() override;
    // Of each window, in the order they were opened. Empty, unless the desktop has just opened this app again.
    const QVariantList& before() const { return m_before; }
    void                keep(const QString& json);             // the same list, as it is now

  private:
    bool         ends() const;                                 // the session: windows that close now were not closed by the user
    void         write();
    QString      m_session, m_file;
    QByteArray   m_now, m_written;
    QTimer       m_soon;
    QVariantList m_before;
};
