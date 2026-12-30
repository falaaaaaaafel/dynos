#include "Memory.hpp"
#include "Places.hpp"
#include "Media.hpp"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>

Memory::Memory(const QString& file) : m_file(file.isEmpty() ? Places::of(QStandardPaths::GenericStateLocation) + "/dynos/photon.json" : file) {
    if (QFile f(m_file); f.size() < 1 << 24 && f.open(QIODevice::ReadOnly))
        m_all = QJsonDocument::fromJson(f.readAll()).object().toVariantMap();
}

double Memory::resumeAt(double at, double length) { return length < 120 || at < 10 || at > length - std::max(8., length * 0.03) ? 0 : at; }

void Memory::keep(const QString& path, const QVariantMap& what) {
    auto one = of(path);
    one.insert(what);
    one["when"] = QDateTime::currentMSecsSinceEpoch();
    m_all[path] = one;
    m_changed   = true;
    if (m_all.size() > MOST) {                                 // the one that was not touched for the longest time goes
        auto old = m_all.constBegin();
        for (auto it = m_all.constBegin(); it != m_all.constEnd(); ++it)
            if (it.value().toMap()["when"].toLongLong() < old.value().toMap()["when"].toLongLong())
                old = it;
        m_all.remove(QString(old.key()));
    }
}
void Memory::forget(const QString& path) { m_changed |= m_all.remove(path) > 0; }
void Memory::clear() { m_changed |= !m_all.isEmpty(), m_all.clear(); }

QVariantList Memory::recent() const {
    QList<QPair<qint64, QString>> order;
    for (auto it = m_all.begin(); it != m_all.end(); ++it)
        order.append({it.value().toMap()["when"].toLongLong(), it.key()});
    std::sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    QVariantList all;
    for (const auto& [when, path] : std::as_const(order)) {
        const bool far = Media::isAddress(path);
        if (all.size() == RECENT)
            break;
        if (!far && !QFileInfo::exists(path))                  // on a disk that is not there now, or gone
            continue;
        auto one     = of(path);
        one["path"]  = path;
        if (one["title"].toString().isEmpty())
            one["title"] = Media::name(path);
        all << one;
    }
    return all;
}

bool Memory::save() {
    if (!m_changed)
        return true;
    QDir().mkpath(QFileInfo(m_file).path());
    QSaveFile f(m_file);
    if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(QJsonObject::fromVariantMap(m_all)).toJson(QJsonDocument::Compact)) < 0)
        return false;
    f.setPermissions(QFile::ReadOwner | QFile::WriteOwner);    // what one watches is nobody else's business
    m_changed = !f.commit();
    return !m_changed;
}
