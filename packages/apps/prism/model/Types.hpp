// What QML may make itself: import Prism.
#pragma once
#include "Bench.hpp"
#include "Chooser.hpp"
#include "Finder.hpp"
#include "Folio.hpp"
#include "Items.hpp"
#include "Printing.hpp"
#include "SheetItem.hpp"
#include "Work.hpp"

#include <QtQml>

namespace Types {
    inline void add() {
        qmlRegisterType<SheetItem>("Prism", 1, 0, "SheetItem");
        qmlRegisterType<Reel>("Prism", 1, 0, "Reel");
        qmlRegisterType<Bench>("Prism", 1, 0, "Bench");
        qmlRegisterType<LoupeItem>("Prism", 1, 0, "LoupeItem");
        qmlRegisterType<AreaItem>("Prism", 1, 0, "AreaItem");
        qmlRegisterType<InkItem>("Prism", 1, 0, "InkItem");
        qmlRegisterType<DiffItem>("Prism", 1, 0, "DiffItem");
        qmlRegisterType<HillItem>("Prism", 1, 0, "HillItem");
        qmlRegisterUncreatableType<Folio>("Prism", 1, 0, "Folio", "Prism opens documents");
        qmlRegisterUncreatableType<Finder>("Prism", 1, 0, "Finder", "Every document has one");
        qmlRegisterUncreatableType<Work>("Prism", 1, 0, "Work", "Every document has some");
        qmlRegisterUncreatableType<Chooser>("Prism", 1, 0, "Chooser", "Prism has one");
        qmlRegisterUncreatableType<Printing>("Prism", 1, 0, "Printing", "Prism has one");
    }
}
