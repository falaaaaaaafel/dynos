#include "Search.hpp"
#include "../core/Files.hpp"
#include "../core/Names.hpp"
#include "../core/Tools.hpp"

#include <QElapsedTimer>
#include <QFileInfo>
#include <QProcess>

namespace {
    class Finder {
      public:
        Finder(const Query& q, const Stop& stop, const Search::Found& found) : m_query(q), m_stop(stop), m_found(found) {
            for (const auto& word : q.text.split(' ', Qt::SkipEmptyParts))
                m_words << Names::plain(word);
            m_clock.start();
        }
        ~Finder() { flush(); }

        bool over() const { return *m_stop || m_many >= Search::MOST; }

        void walk() {
            QStringList left{m_query.root};
            while (!left.isEmpty() && !over()) {
                const auto   folder = left.takeFirst();        // what is near comes first
                QList<Entry> all;
                try { all = Entries::in(folder); } catch (const Trouble&) { continue; } // not ours to read
                for (auto& e : all) {
                    if (e.hidden && !m_query.hidden)
                        continue;
                    if (e.folder && !e.link)
                        left << e.path;
                    if (named(e.name))
                        take(e);
                }
                if (m_clock.elapsed() > 120)
                    flush();
            }
        }

        // rg is quick, grep is everywhere. Both say which files have the text in them, divided by zeros.
        void read() {
            const bool  quick = Tools::missing({"rg"}).isEmpty();
            QStringList how   = quick ? QStringList{"--files-with-matches", "--null", "--no-messages", "--no-ignore", "--no-config", "--fixed-strings", "--ignore-case", "--max-filesize", "50M"}
                                      : QStringList{"-r", "-l", "-I", "-s", "-i", "-F", "--null"};
            if (quick && m_query.hidden)
                how << "--hidden";
            QProcess process;
            process.start(quick ? "rg" : "grep", how << "-e" << m_query.text << "--" << m_query.root);
            process.closeWriteChannel();
            QByteArray rest;
            const auto hear = [&] {
                rest += process.readAllStandardOutput();
                for (qsizetype end; (end = rest.indexOf('\0')) >= 0; rest.remove(0, end + 1)) {
                    const auto path = Files::text(rest.left(end));
                    if (!m_query.hidden && QStringView(path).mid(m_query.root.size()).contains(u"/."))
                        continue;
                    if (const auto e = Entries::of(path))
                        take(*e);
                }
                flush();
            };
            while (!process.waitForFinished(80) && process.state() != QProcess::NotRunning && !over())
                hear();
            if (over())
                process.kill();
            process.waitForFinished();
            hear();
        }

      private:
        bool named(const QString& name) const {
            const auto text = Names::plain(name);
            return std::all_of(m_words.begin(), m_words.end(), [&](const QString& word) { return text.contains(word); });
        }
        void take(Entry e) {
            const auto& q = m_query;
            if (over() || (!q.group.isEmpty() && e.group != q.group) || (!q.tag.isEmpty() && !e.tags.contains(q.tag, Qt::CaseInsensitive)) || (q.after && e.modified < q.after) || (q.before && e.modified >= q.before)
                || (q.least >= 0 && (e.folder || e.size < q.least)) || (q.most >= 0 && (e.folder || e.size > q.most)))
                return;
            e.where = QFileInfo(e.path).path();
            m_all << e;
            ++m_many;
        }
        void flush() {
            if (!m_all.isEmpty() && !*m_stop)
                m_found(m_all);
            m_all.clear();
            m_clock.restart();
        }

        const Query&         m_query;
        const Stop           m_stop;
        const Search::Found& m_found;
        QStringList          m_words;
        QList<Entry>         m_all;
        int                  m_many = 0;
        QElapsedTimer        m_clock;
    };
}

Query Query::from(const QVariantMap& m) {
    return {m["root"].toString(), m["text"].toString().trimmed(), m["inside"].toBool(), m["group"].toString(), m["tag"].toString(), m["after"].toLongLong(), m["before"].toLongLong(), m.value("least", -1).toLongLong(), m.value("most", -1).toLongLong(), m["hidden"].toBool()};
}
QVariantMap Query::map() const {
    return {{"root", root}, {"text", text}, {"inside", inside}, {"group", group}, {"tag", tag}, {"after", after}, {"before", before}, {"least", least}, {"most", most}, {"hidden", hidden}};
}
bool Query::empty() const { return text.isEmpty() && group.isEmpty() && tag.isEmpty() && !after && !before && least < 0 && most < 0; }

void Search::run(const Query& query, const Stop& stop, const Found& found) {
    if (query.empty() || query.root.isEmpty())
        return;
    Finder finder(query, stop, found);
    if (query.inside && !query.text.isEmpty())
        finder.read();
    else
        finder.walk();
}
