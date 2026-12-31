#include "Mpv.hpp"

#include <QGuiApplication>
#include <QOpenGLContext>
#include <clocale>
#include <cstdlib>
#include <list>
#include <mpv/client.h>
#include <mpv/render_gl.h>
#include <mutex>

struct Mpv::Core {
    mpv_handle* mpv = nullptr;
    ~Core() { if (mpv) mpv_terminate_destroy(mpv); }
};
struct Mpv::Link {
    std::mutex guard;
    Mpv*       engine = nullptr;
};

namespace {
    // A QVariant as a node, with all that it points to.
    class Node {
      public:
        explicit Node(const QVariant& v) { fill(node, v); }
        mpv_node node{};

      private:
        void fill(mpv_node& n, const QVariant& v) {
            switch (v.typeId()) {
                case QMetaType::Bool: n.format = MPV_FORMAT_FLAG; n.u.flag = v.toBool(); break;
                case QMetaType::Int: case QMetaType::UInt: case QMetaType::LongLong: case QMetaType::ULongLong: n.format = MPV_FORMAT_INT64; n.u.int64 = v.toLongLong(); break;
                case QMetaType::Double: case QMetaType::Float: n.format = MPV_FORMAT_DOUBLE; n.u.double_ = v.toDouble(); break;
                case QMetaType::QVariantList: case QMetaType::QStringList: {
                    const auto all = v.toList();
                    auto&      l   = list(n, MPV_FORMAT_NODE_ARRAY, all.size());
                    for (int i = 0; i < l.num; ++i)
                        fill(l.values[i], all[i]);
                    break;
                }
                case QMetaType::QVariantMap: {
                    const auto all = v.toMap();
                    auto&      l   = list(n, MPV_FORMAT_NODE_MAP, all.size());
                    m_names.emplace_back(size_t(all.size()));
                    l.keys = m_names.back().data();
                    int i  = 0;
                    for (auto it = all.begin(); it != all.end(); ++it, ++i)
                        l.keys[i] = word(it.key()), fill(l.values[i], it.value());
                    break;
                }
                default: n.format = MPV_FORMAT_STRING; n.u.string = word(v.toString());
            }
        }
        mpv_node_list& list(mpv_node& n, mpv_format format, qsizetype count) {
            m_values.emplace_back(size_t(count) + 1);
            m_lists.push_back({int(count), m_values.back().data(), nullptr});
            n.format = format, n.u.list = &m_lists.back();
            return m_lists.back();
        }
        char* word(const QString& s) { m_words.push_back(s.toUtf8()); return m_words.back().data(); }
        std::list<QByteArray>            m_words;
        std::list<std::vector<mpv_node>> m_values;
        std::list<std::vector<char*>>    m_names;
        std::list<mpv_node_list>         m_lists;
    };
    QVariant valueOf(const mpv_node& n) {
        switch (n.format) {
            case MPV_FORMAT_STRING: return QString::fromUtf8(n.u.string);
            case MPV_FORMAT_FLAG: return n.u.flag != 0;
            case MPV_FORMAT_INT64: return qlonglong(n.u.int64);
            case MPV_FORMAT_DOUBLE: return n.u.double_;
            case MPV_FORMAT_NODE_ARRAY: {
                QVariantList all;
                for (int i = 0; i < n.u.list->num; ++i)
                    all << valueOf(n.u.list->values[i]);
                return all;
            }
            case MPV_FORMAT_NODE_MAP: {
                QVariantMap all;
                for (int i = 0; i < n.u.list->num; ++i)
                    all[QString::fromUtf8(n.u.list->keys[i])] = valueOf(n.u.list->values[i]);
                return all;
            }
            case MPV_FORMAT_BYTE_ARRAY: return QByteArray(static_cast<const char*>(n.u.ba->data), qsizetype(n.u.ba->size));
            default: return {};
        }
    }

    class MpvCanvas : public Engine::Canvas {
      public:
        MpvCanvas(std::shared_ptr<Mpv::Core> core, std::shared_ptr<Mpv::Link> link) : m_core(std::move(core)), m_link(std::move(link)) {}
        ~MpvCanvas() override { if (m_at) mpv_render_context_free(m_at); } // before the handle goes, and with the same OpenGL as it began
        bool begin(bool gl) {
            mpv_opengl_init_params calls{[](void*, const char* name) { return reinterpret_cast<void*>(QOpenGLContext::currentContext()->getProcAddress(name)); }, nullptr};
            void*                  display = nullptr;
#if QT_CONFIG(wayland)
            if (auto* wayland = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>())
                display = wayland->display();                  // so that pictures can go from the decoder to the screen without a copy
#endif
            mpv_render_param all[] = {{MPV_RENDER_PARAM_API_TYPE, const_cast<char*>(gl ? MPV_RENDER_API_TYPE_OPENGL : MPV_RENDER_API_TYPE_SW)},
                {gl ? MPV_RENDER_PARAM_OPENGL_INIT_PARAMS : MPV_RENDER_PARAM_INVALID, &calls}, {display ? MPV_RENDER_PARAM_WL_DISPLAY : MPV_RENDER_PARAM_INVALID, display}, {MPV_RENDER_PARAM_INVALID, nullptr}};
            if (mpv_render_context_create(&m_at, m_core->mpv, all) < 0) {
                m_at = nullptr;
                return false;
            }
            mpv_render_context_set_update_callback(m_at, [](void* link) {
                auto*                       l = static_cast<Mpv::Link*>(link);
                const std::lock_guard<std::mutex> hold(l->guard);
                if (l->engine)
                    emit l->engine->redraw();
            }, m_link.get());
            return true;
        }
        void paint(uint framebuffer, const QSize& size) override {
            mpv_opengl_fbo target{int(framebuffer), size.width(), size.height(), 0};
            int            no = 0, depth = 8;
            mpv_render_param all[] = {{MPV_RENDER_PARAM_OPENGL_FBO, &target}, {MPV_RENDER_PARAM_FLIP_Y, &no}, {MPV_RENDER_PARAM_DEPTH, &depth}, {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &no}, {MPV_RENDER_PARAM_INVALID, nullptr}};
            mpv_render_context_render(m_at, all);
        }
        QImage paint(const QSize& size) override {
            // Rows and their beginning at multiples of 64: otherwise mpv draws elsewhere and copies all of it.
            const size_t each = (size_t(size.width()) * 4 + 63) & ~size_t(63);
            auto*        own = size.isEmpty() ? nullptr : static_cast<uchar*>(std::aligned_alloc(64, each * size_t(size.height())));
            if (!own)
                return {};
            QImage out(own, size.width(), size.height(), qsizetype(each), QImage::Format_RGB32, [](void* p) { std::free(p); }, own);
            out.fill(Qt::black);
            int    wide[2] = {size.width(), size.height()};
            size_t row     = size_t(out.bytesPerLine());
            int    no      = 0;                                // the interface does not wait until the picture is due
            mpv_render_param all[] = {{MPV_RENDER_PARAM_SW_SIZE, wide}, {MPV_RENDER_PARAM_SW_FORMAT, const_cast<char*>("bgr0")}, {MPV_RENDER_PARAM_SW_STRIDE, &row}, {MPV_RENDER_PARAM_SW_POINTER, out.bits()}, {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &no}, {MPV_RENDER_PARAM_INVALID, nullptr}};
            mpv_render_context_render(m_at, all);
            return out;
        }
        void shown() override { mpv_render_context_report_swap(m_at); }

      private:
        std::shared_ptr<Mpv::Core> m_core;
        std::shared_ptr<Mpv::Link> m_link;
        mpv_render_context*        m_at = nullptr;
    };
}

Mpv::Mpv(QObject* parent) : Engine(parent) {
    std::setlocale(LC_NUMERIC, "C");                           // it refuses to work where 1.5 is written 1,5
    auto core = std::make_shared<Core>();
    core->mpv = mpv_create();
    if (!core->mpv)
        return;
    // Nothing of the user's own mpv, no scripts, no downloader for sites, no playlist that a file brings along.
    for (const auto& [name, value] : std::initializer_list<std::pair<const char*, const char*>>{
             {"config", "no"}, {"load-scripts", "no"}, {"ytdl", "no"}, {"osc", "no"}, {"osd-level", "0"}, {"terminal", "no"}, {"input-default-bindings", "no"}, {"input-vo-keyboard", "no"},
             {"load-unsafe-playlists", "no"}, {"autocreate-playlist", "no"}, {"access-references", "no"}, {"ordered-chapters", "no"}, {"resume-playback", "no"}, {"save-position-on-quit", "no"},
             {"vo", "libmpv"}, {"hwdec", "auto-safe"}, {"idle", "yes"}, {"keep-open", "yes"}, {"keep-open-pause", "yes"}, {"audio-client-name", "Photon"}, {"audio-pitch-correction", "yes"}, {"volume-max", "100"},
             {"sub-auto", "fuzzy"}, {"sub-file-paths", "Subs:subs:Subtitles:subtitles"}, {"audio-file-auto", "no"}, {"sub-font", "Inter"}, {"audio-display", "embedded-first"}, {"image-display-duration", "inf"},
             {"demuxer-max-bytes", "96MiB"}, {"demuxer-max-back-bytes", "32MiB"}, {"cache", "auto"}, {"hr-seek", "default"}, {"network-timeout", "20"}})
        if (const int e = mpv_set_option_string(core->mpv, name, value); e < 0) // one that this version does not know is no reason to stop
            refuse(QStringLiteral("%1=%2").arg(name, value), mpv_error_string(e));
    mpv_request_log_messages(core->mpv, tells);
    if (mpv_initialize(core->mpv) < 0)
        return;
    m_core         = std::move(core);
    m_link         = std::make_shared<Link>();
    m_link->engine = this;
    mpv_set_wakeup_callback(m_core->mpv, [](void* link) {
        auto*                             l = static_cast<Link*>(link);
        const std::lock_guard<std::mutex> hold(l->guard);
        if (l->engine)
            QMetaObject::invokeMethod(l->engine, &Mpv::hear, Qt::QueuedConnection);
    }, m_link.get());
}
Mpv::~Mpv() {
    if (!m_core)
        return;
    {
        const std::lock_guard<std::mutex> hold(m_link->guard);
        m_link->engine = nullptr;
    }
    mpv_set_wakeup_callback(m_core->mpv, nullptr, nullptr);
    const char* stop[] = {"stop", nullptr};
    mpv_command_async(m_core->mpv, 0, stop);                   // the window may still hold the canvas for a moment
}

void Mpv::command(const QVariantList& words) {
    if (Node node{QVariant(words)}; m_core)
        mpv_command_node_async(m_core->mpv, ask(words.value(0).toString() + ' ' + words.value(1).toString()), &node.node);
}
void Mpv::set(const QString& name, const QVariant& value) {
    if (Node node{value}; m_core)
        mpv_set_property_async(m_core->mpv, ask(name + '=' + value.toString()), name.toUtf8(), MPV_FORMAT_NODE, &node.node);
}
void Mpv::watch(const QStringList& names) {
    m_watched += names;
    for (const auto& name : names)
        if (m_core)
            mpv_observe_property(m_core->mpv, 0, name.toUtf8(), MPV_FORMAT_NODE);
}

QImage Mpv::still() {
    Node     ask{QVariantList{"screenshot-raw", "video"}};
    mpv_node said{};
    if (!m_core || mpv_command_node(m_core->mpv, &ask.node, &said) < 0)
        return {};
    const auto all = valueOf(said).toMap();
    mpv_free_node_contents(&said);
    const auto data = all["data"].toByteArray();
    const int  w = all["w"].toInt(), h = all["h"].toInt(), row = all["stride"].toInt();
    if (w < 1 || h < 1 || row < w * 4 || data.size() < qsizetype(row) * h || !all["format"].toString().startsWith("bgr"))
        return {};
    return QImage(reinterpret_cast<const uchar*>(data.constData()), w, h, row, QImage::Format_RGB32).copy();
}

std::shared_ptr<Engine::Canvas> Mpv::canvas(bool gl) {
    if (!m_core)
        return nullptr;
    auto c = std::make_shared<MpvCanvas>(m_core, m_link);
    return c->begin(gl) ? c : nullptr;
}

void Mpv::refuse(const QString& what, const char* why) {
    if (refusals.size() >= 500)
        refusals.removeFirst();
    refusals << what.left(300) + ": " + QString::fromUtf8(why).trimmed();
}

void Mpv::hear() {
    while (m_core) {
        const auto* e = mpv_wait_event(m_core->mpv, 0);
        if (e->event_id == MPV_EVENT_NONE)
            return;
        if (e->event_id == MPV_EVENT_PROPERTY_CHANGE) {
            const auto* p = static_cast<const mpv_event_property*>(e->data);
            const auto  name = QString::fromUtf8(p->name);
            const auto  v    = p->format == MPV_FORMAT_NODE ? valueOf(*static_cast<const mpv_node*>(p->data)) : QVariant();
            m_known[name] = v;
            emit changed(name, v);
        } else if (e->event_id == MPV_EVENT_COMMAND_REPLY || e->event_id == MPV_EVENT_SET_PROPERTY_REPLY) {
            if (const auto what = m_asks.take(e->reply_userdata); e->error < 0)
                refuse(what, mpv_error_string(e->error));
        } else if (e->event_id == MPV_EVENT_LOG_MESSAGE) {
            const auto* m = static_cast<const mpv_event_log_message*>(e->data);
            refuse(QStringLiteral("log %1").arg(QString::fromUtf8(m->prefix)), m->text);
        } else if (e->event_id == MPV_EVENT_FILE_LOADED) {
            // It says this first and the facts later, when it has the time: until then those of the file before would be taken for its own.
            m_facts.clear();
            for (const auto& name : std::as_const(m_watched))
                if (mpv_get_property_async(m_core->mpv, ++m_asked, name.toUtf8(), MPV_FORMAT_NODE) >= 0)
                    m_facts[m_asked] = name;
            if (m_facts.isEmpty())
                emit opened();
        } else if (e->event_id == MPV_EVENT_GET_PROPERTY_REPLY) {
            const auto* p = static_cast<const mpv_event_property*>(e->data);
            if (const auto name = m_facts.take(e->reply_userdata); !name.isEmpty()) {
                m_known[name] = e->error >= 0 && p->format == MPV_FORMAT_NODE ? valueOf(*static_cast<const mpv_node*>(p->data)) : QVariant();
                if (m_facts.isEmpty())
                    emit opened();
            }
        } else if (e->event_id == MPV_EVENT_START_FILE)
            m_facts.clear();
        else if (e->event_id == MPV_EVENT_END_FILE) {
            m_facts.clear();
            const auto* end = static_cast<const mpv_event_end_file*>(e->data);
            emit ended(end->reason == MPV_END_FILE_REASON_EOF ? QStringLiteral("eof") : end->reason == MPV_END_FILE_REASON_ERROR ? QString::fromUtf8(mpv_error_string(end->error)) : QStringLiteral("stop"));
        }
    }
}
