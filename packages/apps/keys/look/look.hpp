#pragma once
#include <QColor>
#include <QFile>
#include <QHash>
#include <QPalette>
#include <QString>

// The look of dynOS for apps made with Qt's widgets: the colours of shell/look/Look.qml, and look.qss with them filled in.
namespace DynosLook {
    struct Colours {
        QString ink, paper, desk, side, sheet, card, line, edge, quiet, control, over, down;
    };

    inline const Colours& colours(bool dark) {
        static const Colours LIGHT = {"#1d1d1f", "#ffffff", "#f5f5f7", "#f2f2f5", "#fbfbfd", "rgba(255,255,255,140)", "rgba(0,0,0,31)", "rgba(0,0,0,82)", "rgba(61,61,66,153)", "rgba(0,0,0,15)", "rgba(0,0,0,26)", "rgba(0,0,0,43)"};
        static const Colours DARK  = {"#f5f5f7", "#1e1e20", "#232326", "#29292c", "#2c2c2f", "rgba(255,255,255,18)", "rgba(255,255,255,36)", "rgba(255,255,255,82)", "rgba(235,235,245,153)", "rgba(255,255,255,23)", "rgba(255,255,255,36)", "rgba(255,255,255,56)"};
        return dark ? DARK : LIGHT;
    }

    inline QPalette palette(bool dark, const QColor& accent) {
        const auto&  c = colours(dark);
        const QColor ink(c.ink), paper(c.paper), desk(c.desk), quiet = dark ? QColor(235, 235, 245, 153) : QColor(61, 61, 66, 153);
        QPalette     p(ink, desk, dark ? desk.lighter(150) : QColor(Qt::white), dark ? desk.darker(150) : desk.darker(170), desk.darker(130), ink, dark ? QColor(Qt::white) : ink, paper, desk);
        p.setColor(QPalette::AlternateBase, desk);
        p.setColor(QPalette::ToolTipBase, QColor(c.sheet));
        p.setColor(QPalette::ToolTipText, ink);
        p.setColor(QPalette::PlaceholderText, quiet);
        p.setColor(QPalette::Highlight, accent);
        p.setColor(QPalette::HighlightedText, Qt::white);
        p.setColor(QPalette::Accent, accent);
        p.setColor(QPalette::Link, accent);
        for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
            p.setColor(QPalette::Disabled, role, quiet);
        return p;
    }

    inline QString sheet(bool dark, const QColor& accent) {
        QFile file(QStringLiteral(":/dynos/look.qss"));
        if (!file.open(QIODevice::ReadOnly))
            return {};
        const auto&                   c     = colours(dark);
        const QHash<QString, QString> NAMES = {{"ink", c.ink}, {"paper", c.paper}, {"desk", c.desk}, {"side", c.side}, {"sheet", c.sheet}, {"card", c.card}, {"line", c.line}, {"edge", c.edge}, {"quiet", c.quiet}, {"control", c.control},
                                               {"over", c.over}, {"down", c.down}, {"accent", accent.name()}, {"pressed", accent.darker(118).name()}, {"mode", dark ? QStringLiteral("dark") : QStringLiteral("light")}};
        const auto                    TEXT  = QString::fromUtf8(file.readAll());
        QString                       out;
        for (qsizetype at = TEXT.indexOf(u"*/") + 2, next; at < TEXT.size(); at = next) {
            next = TEXT.indexOf(u'@', at);
            out += QStringView(TEXT).mid(at, next < 0 ? -1 : next - at);
            if (next < 0)
                break;
            const auto FROM = ++next;
            while (next < TEXT.size() && TEXT[next].isLetter())
                ++next;
            out += NAMES.value(TEXT.mid(FROM, next - FROM));
        }
        return out;
    }
}
