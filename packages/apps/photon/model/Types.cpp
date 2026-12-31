#include "Types.hpp"
#include "Awake.hpp"
#include "Cutter.hpp"
#include "Loudness.hpp"
#include "Picture.hpp"
#include "Views.hpp"

#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWindow>

void Types::beforeQt() {
    // mpv draws with OpenGL, and the shaders of the desktop are made for it too.
    if (qEnvironmentVariable("QT_QUICK_BACKEND") != "software")
        QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
}
Photon* Types::add(QQmlEngine& engine, const QString& folder) {
    Player::folder = folder + "/shaders";
    static const auto once = [] {
        constexpr auto URI = "Dynos.Photon";
        qmlRegisterType<Picture>(URI, 1, 0, "Picture");
        qmlRegisterType<Scope>(URI, 1, 0, "Scope");
        qmlRegisterType<CameraView>(URI, 1, 0, "CameraView");
        qmlRegisterType<PastLevels>(URI, 1, 0, "PastLevels");
        qmlRegisterType<TitleView>(URI, 1, 0, "TitleView");
        qmlRegisterType<Loudness>(URI, 1, 0, "Loudness");
        qmlRegisterType<LoudnessCurve>(URI, 1, 0, "LoudnessCurve");
        qmlRegisterType<Awake>(URI, 1, 0, "Awake");
        const QString why = "It comes from photon";
        qmlRegisterUncreatableType<Player>(URI, 1, 0, "Player", why);
        qmlRegisterUncreatableType<Cutter>(URI, 1, 0, "Cutter", why);
        qmlRegisterUncreatableType<Queue>(URI, 1, 0, "Queue", why);
        qmlRegisterUncreatableType<Recorder>(URI, 1, 0, "Recorder", why);
        qmlRegisterUncreatableType<Desktop>(URI, 1, 0, "Desktop", why);
        qmlRegisterUncreatableType<Chooser>(URI, 1, 0, "Chooser", why);
        return true;
    }();
    Q_UNUSED(once)
    auto* photon = new Photon(&engine);
    engine.addImageProvider("still", new Stills(photon->fetcher()));
    engine.rootContext()->setContextProperty("photon", photon);
    return photon;
}
