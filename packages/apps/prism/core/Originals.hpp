// What a file was before Prism first changed it, and how it became what it is: so that it can be reverted, and a picture that was
// drawn on can be drawn on further, even after it was closed. Kept beside the other data of the app, never inside the file.
#pragma once
#include "Mark.hpp"
#include "Recipe.hpp"
#include "Safe.hpp"

#include <optional>

class Originals {
  public:
    struct Kept {
        QByteArray  original;
        Recipe      recipe;
        QList<Mark> marks;
        Safe::Stamp stamp;                                     // the file as Prism wrote it: if another program changed it, only `original` counts
    };
    explicit Originals(QString folder, qint64 most = 2LL << 30);
    bool                has(const QString& path) const;
    bool                goesOn(const QString& path) const;     // false: another program's file is there now, and what is kept is not where it came from
    std::optional<Kept> of(const QString& path) const;
    void keep(const QString& path, const QByteArray& original, const Recipe& recipe = {}, const QList<Mark>& marks = {}); // an original that is there already stays the first one
    void forget(const QString& path);                          // after a redaction, above all
    void forgetAll();
    qint64 size() const;

  private:
    QString at(const QString& path) const;
    void    trim();
    QString m_folder;
    qint64  m_most;
};
