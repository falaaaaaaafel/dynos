#include "Originals.hpp"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <algorithm>

namespace {
    Safe::Stamp stampOf(const QJsonObject& o) { return {o["size"].toString().toLongLong(), o["changed"].toString().toLongLong(), o["inode"].toString().toULongLong()}; }
}

Originals::Originals(QString folder, qint64 most) : m_folder(std::move(folder)), m_most(most) {}

QString Originals::at(const QString& path) const {
    const QFileInfo i(path);
    const auto      real = i.exists() ? i.canonicalFilePath() : i.absoluteFilePath();
    return m_folder + '/' + QString::fromLatin1(QCryptographicHash::hash(real.toUtf8(), QCryptographicHash::Sha256).toHex().left(40));
}
bool Originals::has(const QString& path) const { return QFileInfo::exists(at(path) + ".original"); }
bool Originals::goesOn(const QString& path) const {
    if (!has(path))
        return true;
    try {
        return stampOf(QJsonDocument::fromJson(Safe::read(at(path) + ".json", 512 << 20)).object()) == Safe::stamp(path);
    } catch (const Trouble&) {
        return false;
    }
}

std::optional<Originals::Kept> Originals::of(const QString& path) const {
    const auto base = at(path);
    if (!QFileInfo::exists(base + ".original"))
        return {};
    try {
        Kept       k;
        const auto o = QJsonDocument::fromJson(Safe::read(base + ".json", 512 << 20)).object();
        k.original   = Safe::read(base + ".original");
        k.recipe     = Recipe::read(o["recipe"].toArray());
        k.stamp      = stampOf(o);
        for (const auto& v : o["marks"].toArray()) {
            auto m = Mark::read(v.toObject());
            if (const auto png = QByteArray::fromBase64(v.toObject()["image"].toString().toLatin1()); !png.isEmpty())
                m.image = QImage::fromData(png, "PNG");
            if (m.kind != Mark::KINDS)
                k.marks << m;
        }
        return k;
    } catch (const Trouble&) {
        return {};
    }
}

void Originals::keep(const QString& path, const QByteArray& original, const Recipe& recipe, const QList<Mark>& marks) {
    const auto base = at(path);
    QDir().mkpath(m_folder);
    QFile::setPermissions(m_folder, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    if (!QFileInfo::exists(base + ".original")) {
        if (original.size() > m_most / 4)                      // one film scan must not push out all others
            return;
        Safe::write(base + ".original", original);
        QFile::setPermissions(base + ".original", QFile::ReadOwner | QFile::WriteOwner);
    }
    QJsonArray all;
    for (const auto& m : marks) {
        auto o = m.json();
        if (!m.image.isNull()) {
            QByteArray b;
            QBuffer    f(&b);
            f.open(QIODevice::WriteOnly);
            m.image.save(&f, "PNG");
            o["image"] = QString::fromLatin1(b.toBase64());
        }
        all << o;
    }
    const auto s = Safe::stamp(path);
    Safe::write(base + ".json", QJsonDocument(QJsonObject{{"recipe", recipe.json()}, {"marks", all}, {"size", QString::number(s.size)}, {"changed", QString::number(s.changed)}, {"inode", QString::number(s.inode)}}).toJson(QJsonDocument::Compact));
    QFile::setPermissions(base + ".json", QFile::ReadOwner | QFile::WriteOwner);
    trim();
}
void Originals::forget(const QString& path) {
    const auto base = at(path);
    QFile::remove(base + ".original");
    QFile::remove(base + ".json");
}
void Originals::forgetAll() {
    for (const auto& f : QDir(m_folder).entryInfoList({"*.original", "*.json"}, QDir::Files))
        QFile::remove(f.filePath());
}
qint64 Originals::size() const {
    qint64 sum = 0;
    for (const auto& f : QDir(m_folder).entryInfoList(QDir::Files))
        sum += f.size();
    return sum;
}
void Originals::trim() {                                       // the ones that were used longest ago go first
    auto   all = QDir(m_folder).entryInfoList({"*.json"}, QDir::Files, QDir::Time | QDir::Reversed);
    qint64 sum = size();
    for (const auto& f : all) {
        if (sum <= m_most)
            return;
        const auto base = f.path() + '/' + f.completeBaseName();
        sum -= f.size() + QFileInfo(base + ".original").size();
        QFile::remove(base + ".original");
        QFile::remove(f.filePath());
    }
}
