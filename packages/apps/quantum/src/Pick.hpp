// What lies under the pointer: a link, a file, a number with its unit, or a word.
#pragma once
#include <QString>

struct Pick {
    enum Kind { Nothing, Word, Link, File, Number };
    Kind    kind = Nothing;
    int     from = 0, to = 0;       // letters of the line
    QString text;                   // of a file without the place in it
    int     row = 0, col = 0;       // of file:row:col
};

Pick wordAt(const QString& line, int letter);
Pick thingAt(const QString& line, int letter); // a file is only what looks like one: ask the disk before you open it
