// What Photon remembers of the files it has played: where one stopped, and which were the last. Nothing in private mode.
#pragma once
#include <QHash>
#include <QString>
#include <QVariant>

class Memory {
  public:
    explicit Memory(const QString& file = {});                 // empty: in the folder of the app
    static constexpr int MOST = 400, RECENT = 24;

    // A film goes on where it was left, but not one that has just begun, is as good as over, or is short.
    static double resumeAt(double at, double length);          // 0: from the start

    QVariantMap  of(const QString& path) const { return m_all.value(path).toMap(); }
    void         keep(const QString& path, const QVariantMap& what); // {at, length, title, …} is added to what is known
    void         forget(const QString& path);
    void         clear();
    QVariantList recent() const;                               // [{path, title, at, length, there}], the newest first
    bool         save();                                       // false: there was no room

  private:
    QString     m_file;
    QVariantMap m_all;
    bool        m_changed = false;
};
