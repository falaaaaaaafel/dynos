// The folders Photon writes to. All of them are asked for here, so that a test can give it a ground of its own: on some
// systems HOME alone does not do that.
#pragma once
#include <QStandardPaths>
#include <QString>

namespace Places {
    inline QString root;                                       // of the tests; empty: the real ones
    inline QString of(QStandardPaths::StandardLocation what) {
        if (root.isEmpty())
            return QStandardPaths::writableLocation(what);
        switch (what) {
            case QStandardPaths::MoviesLocation: return root + "/Videos";
            case QStandardPaths::MusicLocation: return root + "/Music";
            case QStandardPaths::PicturesLocation: return root + "/Pictures";
            case QStandardPaths::GenericCacheLocation: return root + "/.cache";
            case QStandardPaths::GenericStateLocation: return root + "/.local/state";
            case QStandardPaths::RuntimeLocation: return root + "/run";
            default: return root;
        }
    }
}
