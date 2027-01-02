// What can become what, and by which program. The tables are in Convert.cpp: a new format is a new line there.
// The original is only read. Programs see it as "in.EXT" in a folder of ours, so no name can mean something to them,
// and what they make gets its name beside the original when it is complete.
#pragma once
#include "Files.hpp"
#include "Tools.hpp"
#include <QVariantMap>

namespace Convert {
    using Files::Bytes;

    struct Task {
        QString from, to;                                      // ids of the formats: "png", "tar.gz"
        QString in, work;                                      // what is read, and the folder for what is made
        QString title, folder;                                 // of the original
        int     quality  = 85;                                 // 1..100
        int     size     = 0;                                  // pixels: the longer side of a picture, the height of a video; 0: as it is
        bool    metadata = true;                               // camera, place, artist
        QString out() const { return work + "/out." + to; }
        QString step() const { return work + "/.step"; }       // a folder for what is made on the way
    };

    QString            formOf(const QString& mime);            // "jpg"; empty if we know nothing to do with it
    QVariantList       targets(const QStringList& mimes);      // what all of them can become: [{ id, label, group, quality, size, metadata, missing, note, most }]
    QList<Tools::Call> plan(const Task& task);                 // the programs to run, one after the other
    QList<Bytes>       run(const Bytes& path, const Bytes& into, const QVariantMap& how, Watch& watch);
    Bytes              bind(const QList<Bytes>& paths, const Bytes& into, Watch& watch); // pictures and PDFs, one after the other, in one PDF
}
