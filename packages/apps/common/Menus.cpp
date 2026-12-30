#include "Menus.hpp"

#include <QDBusConnection>
#include <QGuiApplication>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTimer>

Menus::Menus(QObject* parent) : QObject(parent) {
    connect(qApp, &QGuiApplication::focusWindowChanged, this, [this](QWindow* w) {
        while (w && w->transientParent())
            w = w->transientParent();
        if (w)
            m_last = w;                                        // the island takes the keyboard while its menus are open
    });
    auto bus = QDBusConnection::sessionBus();
    if (bus.isConnected() && bus.registerObject("/org/dynos/Menus", this, QDBusConnection::ExportAllSlots))
        bus.registerService(name(QCoreApplication::applicationPid()));
}

void Menus::add(QWindow* window, const QJSValue& all, const QJSValue& choose) {
    m_offers.removeIf([&](const Offer& o) { return !o.window || o.window == window; });
    m_offers << Offer{window, all, choose};
}

Menus::Offer* Menus::front() {
    Offer* best = nullptr;
    for (auto& o : m_offers)
        if (o.window && (!best || o.window == m_last))
            best = &o;
    return best;
}

QString Menus::All() {
    auto* o = front();
    if (!o)
        return "[]";
    const auto text = o->all.call();
    return text.isError() ? QString("[]") : text.toString();
}

void Menus::Choose(const QString& id, const QString& value) {
    auto* o = front();
    if (!o)
        return;
    const QVariant    given = QJsonDocument::fromJson(value.toUtf8()).array().first().toVariant();
    QPointer<QWindow> window = o->window;
    if (window->isActive())
        return run(window, id, given);
    // The keyboard is on its way back from the island. Before it is here, Wayland shows us no clipboard: Paste would find nothing.
    auto* wait = new QTimer(this);
    wait->setSingleShot(true);
    const auto go = [this, wait, window, id, given] {
        if (!wait->property("done").toBool()) {
            wait->setProperty("done", true);
            wait->deleteLater();
            run(window, id, given);
        }
    };
    connect(wait, &QTimer::timeout, this, go);
    connect(window, &QWindow::activeChanged, wait, [window, go] {
        if (window && window->isActive())
            QTimer::singleShot(0, window, go);                 // the clipboard comes right after the keyboard
    });
    wait->start(600);
}

void Menus::run(QPointer<QWindow> window, const QString& id, const QVariant& value) {
    for (const auto& o : std::as_const(m_offers))
        if (window && o.window == window) {
            auto* engine = qjsEngine(window);
            o.choose.call({QJSValue(id), engine && value.isValid() ? engine->toScriptValue(value) : QJSValue()});
            return;                                            // the list may be another one now
        }
}
