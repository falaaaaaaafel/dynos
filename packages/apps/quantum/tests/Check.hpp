// The little that a test needs.
#pragma once
#include "../src/Paper.hpp"
#include <QDebug>
#include <QElapsedTimer>
#include <iostream>

inline int failed = 0, passed = 0;

template <typename A, typename B> void same(const A& seen, const B& wanted, const char* what, int line) {
    if (seen == wanted) {
        ++passed;
        return;
    }
    ++failed;
    QString text;
    QDebug(&text).nospace() << "FAILED line " << line << ": " << what << "\n  seen   " << seen << "\n  wanted " << wanted;
    std::cout << text.toStdString() << std::endl;
}
#define SAME(seen, wanted) same(seen, wanted, #seen, __LINE__)
#define OK(what) same(bool(what), true, #what, __LINE__)
#define IS(seen, wanted) same(QString(seen), QString(wanted), #seen, __LINE__)

inline int result() {
    std::cout << passed << " passed, " << failed << " failed" << std::endl;
    return failed > 0;
}

// Someone who writes down what the screen says.
struct Notes : ScreenEars {
    QByteArray        answers, clipboard;
    QStringList       titles, folders, news;
    int               bells = 0;
    QList<Command>    done;
    void answer(const QByteArray& b) override { answers += b; }
    void titled(const QString& t) override { titles << t; }
    void went(const QString& h, const QString& f) override { folders << h + ":" + f; }
    void rang() override { ++bells; }
    void copied(const QByteArray& t) override { clipboard = t; }
    void announced(const QString& t, const QString& b) override { news << t + "|" + b; }
    void began(Command&) override {}
    void ended(const Command& c) override { done << c; }
};

struct Board : Notes {
    Screen screen;
    Board(int cols, int rows, int history = 100000) : screen(*this, cols, rows, history) {}
    void    say(const QByteArray& b) { screen.feed(b.data(), size_t(b.size())); }
    QString row(int y) const {
        QString out;
        for (int x = 0; x < screen.row(y).length(false); ++x)
            out += screen.row(y).cells[x].rune == Rune::EMPTY ? QString(" ") : Rune::text(screen.row(y).cells[x].rune);
        return out;
    }
    QString all() const {          // the rows of the screen, without the empty ones at the end
        QStringList out;
        for (int y = 0; y < screen.rows(); ++y)
            out << row(y);
        while (!out.isEmpty() && out.last().isEmpty())
            out.removeLast();
        return out.join('/');
    }
    QString roll() const {         // everything, as rows
        QStringList out;
        const Paper paper(screen);
        paper.read(0, int(paper.rows()), [&](int, Place from, const Cell* c, int n) {
            QString text;
            for (int i = 0; i < n; ++i)
                text += c[i].rune == Rune::EMPTY ? QString(" ") : Rune::text(c[i].rune);
            while (text.endsWith(' '))
                text.chop(1);
            out << text;
            (void)from;
        });
        while (!out.isEmpty() && out.last().isEmpty())
            out.removeLast();
        return out.join('/');
    }
    const Cell& cell(int y, int x) const { return screen.row(y).cells[x]; }
    QString     at() const { return QString("%1,%2").arg(screen.cursor().row).arg(screen.cursor().col); }
};
