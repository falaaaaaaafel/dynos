#include "Desktop.hpp"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QQuickWindow>
#include <algorithm>

Desktop::Desktop(QObject* parent) : QObject(parent), m_there(qEnvironmentVariableIsSet("HYPRLAND_INSTANCE_SIGNATURE") && !Tool::path("hyprctl").isEmpty()) {}

void Desktop::run(const QStringList& arguments, std::function<void(const QByteArray&)> then) {
    if (!m_there)
        return;
    auto* tool = new Tool(this);
    connect(tool, &Tool::done, this, [tool, then](const QString&) {
        if (then)
            then(tool->said());
        tool->deleteLater();
    });
    tool->start({"hyprctl", arguments, {}, false, true});
}

// Windows of one program are told apart by their titles only: ours gets one for a moment that nobody else has.
void Desktop::tell(QQuickWindow* window, std::function<QStringList(const QVariantMap&)> what) {
    if (!m_there || !window)
        return;
    run({"-j", "clients"}, [this, w = QPointer<QQuickWindow>(window), what](const QByteArray& json) {
        if (!w)
            return;
        QVariantMap found;
        int         same = 0;
        for (const auto& v : QJsonDocument::fromJson(json).array()) {
            const auto c = v.toObject();
            if (qint64(c["pid"].toDouble()) != QCoreApplication::applicationPid() || c["title"].toString() != w->title())
                continue;
            ++same;
            if (found.isEmpty() || (w->isActive() && c["focusHistoryID"].toInt() == 0))
                found = c.toVariantMap();
        }
        for (const auto& lua : same ? what(found) : QStringList())
            run({"dispatch", lua});
    });
}

void Desktop::resize(QQuickWindow* window, int wide, int high) {
    if (!window)
        return;
    if (!m_there || !window->isExposed())                      // the compositor does not know a window that is not there yet
        window->resize(wide, high);
    tell(window, [wide, high, screen = window->screen()->availableGeometry()](const QVariantMap& c) -> QStringList {
        const auto at = c["at"].toList(), size = c["size"].toList();
        const auto id = c["address"].toString();
        const int  x = std::clamp(at.value(0).toInt() + (size.value(0).toInt() - wide) / 2, screen.left(), std::max(screen.left(), screen.right() + 1 - wide));
        const int  y = std::clamp(at.value(1).toInt() + (size.value(1).toInt() - high) / 2, screen.top(), std::max(screen.top(), screen.bottom() + 1 - high));
        return {QStringLiteral("hl.dsp.window.resize({ x = %1, y = %2, window = \"address:%3\" })").arg(wide).arg(high).arg(id), QStringLiteral("hl.dsp.window.move({ x = %1, y = %2, window = \"address:%3\" })").arg(x).arg(y).arg(id)};
    });
}
void Desktop::place(QQuickWindow* window, int x, int y) {
    if (!m_there && window)
        window->setPosition(x, y);
    tell(window, [x, y](const QVariantMap& c) { return QStringList{QStringLiteral("hl.dsp.window.move({ x = %1, y = %2, window = \"address:%3\" })").arg(x).arg(y).arg(c["address"].toString())}; });
}
void Desktop::pin(QQuickWindow* window, bool on) {
    if (!m_there && window)
        window->setFlag(Qt::WindowStaysOnTopHint, on);
    tell(window, [on](const QVariantMap& c) { return QStringList{QStringLiteral("hl.dsp.window.pin({ action = \"%1\", window = \"address:%2\" })").arg(on ? "enable" : "disable", c["address"].toString())}; });
}
void Desktop::keepShape(QQuickWindow* window, bool on) {
    tell(window, [on](const QVariantMap& c) { return QStringList{QStringLiteral("hl.dsp.window.set_prop({ prop = \"keep_aspect_ratio\", value = \"%1\", window = \"address:%2\" })").arg(on ? 1 : 0).arg(c["address"].toString())}; });
}
void Desktop::stopKey(bool on) {
    if (on)
        run({"eval", QStringLiteral("hl.bind(\"SUPER + CTRL + Escape\", hl.dsp.exec_cmd(\"dynos-photon --stop\"))")});
    else
        run({"eval", QStringLiteral("hl.unbind(\"SUPER + CTRL + Escape\")")});
}

QVariantList Desktop::screensOf(const QByteArray& json) {
    QVariantList all;
    for (const auto& v : QJsonDocument::fromJson(json).array()) {
        const auto   m = v.toObject();
        const double scale = m["scale"].toDouble(1) > 0 ? m["scale"].toDouble(1) : 1;
        const bool   turned = m["transform"].toInt() % 2;
        const double w = m[turned ? "height" : "width"].toDouble() / scale, h = m[turned ? "width" : "height"].toDouble() / scale;
        const auto   title = m["name"].toString().startsWith("eDP") ? QStringLiteral("Built-in Display") : m["model"].toString().isEmpty() ? m["name"].toString() : m["model"].toString();
        all << QVariantMap{{"name", m["name"].toString()}, {"title", title}, {"x", m["x"].toInt()}, {"y", m["y"].toInt()}, {"wide", int(w)}, {"high", int(h)}, {"active", m["focused"].toBool()}, {"desk", m["activeWorkspace"].toObject()["id"].toInt()}};
    }
    return all;
}
QVariantList Desktop::windowsOf(const QByteArray& json, const QByteArray& screens, qint64 own) {
    QList<int> seen;                                           // desktops that are on a screen now
    for (const auto& s : screensOf(screens))
        seen << s.toMap()["desk"].toInt();
    QList<QPair<int, QVariantMap>> all;
    for (const auto& v : QJsonDocument::fromJson(json).array()) {
        const auto c = v.toObject();
        const auto at = c["at"].toArray(), size = c["size"].toArray();
        if (!c["mapped"].toBool(true) || c["hidden"].toBool() || qint64(c["pid"].toDouble()) == own || !seen.contains(c["workspace"].toObject()["id"].toInt()) || size.at(0).toInt() < 40)
            continue;
        all.append({c["focusHistoryID"].toInt(), {{"address", c["address"].toString()}, {"title", c["title"].toString()}, {"app", c["class"].toString()}, {"x", at.at(0).toInt()}, {"y", at.at(1).toInt()}, {"wide", size.at(0).toInt()}, {"high", size.at(1).toInt()}}});
    }
    std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    QVariantList out;
    for (const auto& [order, w] : std::as_const(all))
        out << w;
    return out;
}
void Desktop::look() {
    run({"-j", "monitors"}, [this](const QByteArray& screens) {
        run({"-j", "clients"}, [this, screens](const QByteArray& clients) {
            m_screens = screensOf(screens);
            m_windows = windowsOf(clients, screens, QCoreApplication::applicationPid());
            emit looked();
        });
    });
}
