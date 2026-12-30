#include "Names.hpp"

#include <QHash>
#include <QRegularExpression>
#include <QSet>

QString Names::plain(const QString& text) {
    QString out = text.normalized(QString::NormalizationForm_KD).toCaseFolded();
    out.removeIf([](QChar c) { return c.category() == QChar::Mark_NonSpacing; });
    return out;
}

// The plain letters, and each number as its length followed by its digits: longer numbers are larger.
QString Names::sortKey(const QString& name) {
    const QString plain = Names::plain(name);
    QString       key;
    key.reserve(plain.size() + 8);
    for (qsizetype i = 0; i < plain.size();) {
        const auto digit = [&](qsizetype at) { return at < plain.size() && plain[at] >= u'0' && plain[at] <= u'9'; };
        if (!digit(i)) {
            key += plain[i++];
            continue;
        }
        while (plain[i] == u'0' && digit(i + 1))
            ++i;
        const auto from = i;
        while (digit(i))
            ++i;
        key += u'0';
        key += QChar(char16_t(u'0' + (i - from)));
        key += QStringView(plain).mid(from, i - from);
    }
    return key + QChar(0) + name;                              // e before é, and no two names are equal
}

qsizetype Names::ending(const QString& name) {
    const auto dot = name.lastIndexOf(u'.');
    if (dot <= 0 || dot == name.size() - 1 || name.size() - dot > 12 || name.indexOf(u' ', dot) >= 0)
        return name.size();
    const auto before = name.lastIndexOf(u'.', dot - 1);
    return before > 0 && QStringView(name).mid(before, dot - before).compare(u".tar", Qt::CaseInsensitive) == 0 ? before : dot;
}

QString Names::wrong(const QString& name) {
    if (name.isEmpty())
        return "A name cannot be empty.";
    if (name == "." || name == "..")
        return "This name is taken by the system.";
    if (name.contains(u'/') || name.contains(QChar(0)))
        return "A name cannot contain “/”.";
    if (name.toUtf8().size() > 255)
        return "This name is too long.";
    return {};
}

namespace {
    // Puts `more` before the ending, and shortens the name if the disk would not take it.
    QString with(const QString& name, bool folder, const QString& more) {
        const auto cut  = folder ? name.size() : Names::ending(name);
        QString    stem = name.left(cut), end = name.mid(cut);
        while (!stem.isEmpty() && (stem + more + end).toUtf8().size() > 255)
            stem.chop(stem.size() > 1 && stem.back().isLowSurrogate() ? 2 : 1);
        return stem + more + end;
    }
}

QString Names::free(const QString& name, bool folder, const Taken& taken) {
    QString at = name;
    for (int n = 2; taken(at); ++n)
        at = with(name, folder, QStringLiteral(" %1").arg(n));
    return at;
}

QString Names::copyOf(const QString& name, bool folder, const Taken& taken) {
    // A copy of "a copy 2" is "a copy 3", not "a copy 2 copy".
    static const QRegularExpression already(" copy( \\d+)?$");
    const auto cut  = folder ? name.size() : ending(name);
    const auto base = name.left(cut).remove(already) + name.mid(cut);
    QString    at   = with(base, folder, " copy");
    for (int n = 2; taken(at); ++n)
        at = with(base, folder, QStringLiteral(" copy %1").arg(n));
    return at;
}

QStringList Names::renamed(const QList<File>& files, const QVariantMap& how) {
    const auto  mode   = how["mode"].toString();
    const bool  before = how["before"].toBool();
    const auto  base   = how["base"].toString();
    QStringList out;
    qint64      number = how["start"].toLongLong();
    for (const auto& f : files) {
        const auto cut  = f.folder ? f.name.size() : ending(f.name);
        QString    stem = f.name.left(cut), end = f.name.mid(cut);
        const auto join = [&](const QString& what) { return before ? what + stem : stem + what; };
        if (mode == "replace") {
            const auto find = how["find"].toString();
            // In the whole name, so that an ending can be corrected as well.
            out << (find.isEmpty() ? f.name : QString(f.name).replace(find, how["with"].toString(), how["exact"].toBool() ? Qt::CaseSensitive : Qt::CaseInsensitive));
            continue;
        }
        if (mode == "add")
            stem = join(how["text"].toString());
        else if (mode == "count" || mode == "date") {
            if (!base.isEmpty())
                stem = base;
            stem = join(mode == "date" ? f.date.toString("yyyy-MM-dd HH.mm.ss") : QStringLiteral("%1").arg(number++, qBound(1, how["digits"].toInt(), 9), 10, QChar(u'0')));
        }
        out << stem + end;
    }
    return out;
}

QStringList Names::problems(const QList<File>& files, const QStringList& to, const Taken& taken) {
    QHash<QString, int> often;
    QSet<QString>       own;
    for (const auto& name : to)
        ++often[name];
    for (const auto& f : files)
        own << f.name;
    QStringList out;
    for (const auto& name : to) {
        auto why = wrong(name);
        if (why.isEmpty() && often[name] > 1)
            why = "Several would get this name.";
        if (why.isEmpty() && !own.contains(name) && taken(name))
            why = "Something with this name is already there.";
        out << why;
    }
    return out;
}
