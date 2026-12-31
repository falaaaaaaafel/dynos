#include "Sound.hpp"

#include <QDataStream>
#include <QIODevice>
#include <QStringList>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
    using std::numbers::pi;
    constexpr int TAPS = 12;
    // Between two samples lie three more: sin(πx)/(πx) under a Kaiser window, for ¼, ½ and ¾ of the way.
    const auto& phases() {
        static const auto all = [] {
            const auto bessel = [](double x) {                 // I₀
                double sum = 1, term = 1;
                for (int k = 1; k < 30; ++k)
                    sum += term *= x * x / (4. * k * k);
                return sum;
            };
            std::array<std::array<float, TAPS>, 3> p{};
            for (int f = 0; f < 3; ++f) {
                double sum = 0;
                for (int i = 0; i < TAPS; ++i) {
                    const double x = i - (TAPS / 2 - 1) - (f + 1) / 4., r = x / (TAPS / 2.), w = std::abs(r) >= 1 ? 0 : bessel(5 * std::sqrt(1 - r * r)) / bessel(5);
                    sum += p[f][i] = float(std::sin(pi * x) / (pi * x) * w);
                }
                for (auto& v : p[f])
                    v = float(v / sum);                        // a constant stays what it is
            }
            return p;
        }();
        return all;
    }
    double power(double square) { return square <= 1e-12 ? Sound::SILENCE : 10 * std::log10(square); }
}

double Sound::decibels(double ratio) { return ratio <= 1e-6 ? SILENCE : 20 * std::log10(ratio); }
double Sound::share(double dB, double floor) { return std::clamp((dB - floor) / -floor, 0., 1.); }
quint8 Sound::byteOf(double dB) { return quint8(std::clamp(std::lround((dB + 96) * 2.5), 0L, 255L)); }
double Sound::ofByte(quint8 b) { return b ? b / 2.5 - 96 : SILENCE; }

Sound::Meter::Meter(int channels, double step, std::function<void(const Level&)> said)
    : m_channels(std::max(1, channels)), m_step(std::max<qsizetype>(1, std::llround(step * RATE))), m_said(std::move(said)), m_voices(size_t(m_channels)) {}

void Sound::Meter::feed(const float* s, qsizetype frames) {
    // K-weighting at 48 kHz: the shelf of a head, then no rumble. Direct form II, transposed.
    constexpr double B0 = 1.53512485958697, B1 = -2.69169618940638, B2 = 1.19839281085285, A1 = -1.69065929318241, A2 = 0.73248077421585;
    constexpr double C1 = -1.99004745483398, C2 = 0.99007225036621;
    const auto&      fine = phases();
    for (qsizetype n = 0; n < frames; ++n) {
        for (int c = 0; c < m_channels; ++c, ++s) {
            auto&        v = m_voices[size_t(c)];
            const double x = std::isfinite(*s) ? *s : 0;
            m_square += x * x;
            m_peak = std::max(m_peak, std::abs(x));
            const double shelf = B0 * x + v.weight[0];
            v.weight[0] = B1 * x - A1 * shelf + v.weight[1];
            v.weight[1] = B2 * x - A2 * shelf;
            const double heard = shelf + v.weight[2];
            v.weight[2] = -2 * shelf - C1 * heard + v.weight[3];
            v.weight[3] = shelf - C2 * heard;
            m_weighted += heard * heard;
            v.past[size_t(v.at)] = v.past[size_t(v.at + TAPS)] = x;
            v.at = (v.at + 1) % TAPS;
            // Only beside a high sample can the curve be higher than all that was seen.
            const double* past = v.past.data() + v.at;
            if (2 * std::max(std::abs(past[TAPS / 2 - 1]), std::abs(past[TAPS / 2])) > m_true) {
                for (const auto& p : fine) {
                    double y = 0;
                    for (int i = 0; i < TAPS; ++i)
                        y += past[i] * double(p[size_t(i)]);
                    m_true = std::max(m_true, std::abs(y));
                }
            }
        }
        if (++m_tenth == RATE / 10) {
            m_tenths.push_back(m_weighted / RATE * 10);
            m_weighted = 0, m_tenth = 0;
        }
        if (++m_count == m_step)
            m_done();
    }
}

void Sound::Meter::m_done() {
    const Level l{power(m_square / double(m_count) / m_channels), decibels(m_peak), decibels(std::max(m_peak, m_true))};
    m_most   = std::max(m_most, l.truePeak);
    m_square = m_peak = m_true = 0;
    m_count  = 0;
    if (m_said)
        m_said(l);
}
void Sound::Meter::finish() {
    if (m_count > 0)
        m_done();
}

double Sound::Meter::loudness() const {
    std::vector<double> blocks;                                // 400 ms, each beginning 100 ms after the last
    for (size_t i = 0; i + 4 <= m_tenths.size(); ++i)
        blocks.push_back((m_tenths[i] + m_tenths[i + 1] + m_tenths[i + 2] + m_tenths[i + 3]) / 4);
    const auto lufs = [](double z) { return z <= 1e-12 ? SILENCE : -0.691 + 10 * std::log10(z); };
    const auto mean = [&](double gate) {
        double sum = 0;
        int    n   = 0;
        for (const double b : blocks)
            if (lufs(b) > gate)
                sum += b, ++n;
        return n ? sum / n : 0;
    };
    return lufs(mean(lufs(mean(-70)) - 10));
}

Sound::Level Sound::Curve::between(double from, double to) const {
    const auto n = rms.size();
    const auto a = std::clamp<qsizetype>(qsizetype(from / step), 0, n), b = std::clamp<qsizetype>(qsizetype(std::ceil(to / step)), std::min(a + 1, n), n);
    double     sum = 0;
    quint8     top = 0;
    for (auto i = a; i < b; ++i) {
        if (const auto r = quint8(rms[i]))
            sum += std::pow(10, ofByte(r) / 10);
        top = std::max(top, quint8(peak[i]));
    }
    return a >= b ? Level{} : Level{power(sum / double(b - a)), ofByte(top), ofByte(top)};
}

QByteArray Sound::Curve::packed() const {
    QByteArray  out;
    QDataStream s(&out, QIODevice::WriteOnly);
    s.setVersion(QDataStream::Qt_6_0);
    s << quint32(0x50686f31) << step << loudness << loudest << qCompress(rms) << qCompress(peak); // "Pho1"
    return out;
}
Sound::Curve Sound::Curve::unpacked(const QByteArray& data) {
    QDataStream s(data);
    s.setVersion(QDataStream::Qt_6_0);
    quint32    mark = 0;
    Curve      c;
    QByteArray r, p;
    s >> mark >> c.step >> c.loudness >> c.loudest >> r >> p;
    if (s.status() != QDataStream::Ok || mark != 0x50686f31 || !(c.step > 0) || r.size() < 4 || p.size() < 4)
        return {};
    c.rms = qUncompress(r), c.peak = qUncompress(p);
    return c.rms.size() == c.peak.size() ? c : Curve{};
}

// ---- filters --------------------------------------------------------------------------------------------------------------

Sound::Chain Sound::chain(const QVariantMap& how, int channels) {
    Chain       c;
    QStringList graph, shape;
    const auto  number = [](double v) { return QString::number(v, 'f', 2); };
    const auto  plain  = [&](const QString& f) { graph << f, shape << f; };
    const auto  live   = [&](const QString& filter, const QString& start, const QString& name, const QString& value) {
        graph << filter + '=' + start + name + '=' + value;
        shape << filter;
        c.words << Word{filter, name, value};
    };
    const auto mix = how.value("mix").toString();
    if (mix == "voices" && channels > 2)                       // the middle speaker has what people say
        plain("pan=stereo|FL<0.5*FL+1.2*FC|FR<0.5*FR+1.2*FC");
    else if (channels != 1 && (mix == "mono" || mix == "left" || mix == "right" || mix == "swap")) {
        plain("aformat=channel_layouts=stereo");
        plain(mix == "mono" ? "pan=stereo|c0=0.5*c0+0.5*c1|c1=0.5*c0+0.5*c1" : mix == "left" ? "pan=stereo|c0=c0|c1=c0" : mix == "right" ? "pan=stereo|c0=c1|c1=c1" : "pan=stereo|c0=c1|c1=c0");
    }
    const auto bands = how.value("bands").toList();
    if (bands.size() == qsizetype(BANDS.size()) && std::any_of(bands.begin(), bands.end(), [](const QVariant& b) { return b.toDouble() != 0; })) {
        double most = 0;
        for (const auto& b : bands)
            most = std::max(most, b.toDouble());
        live("volume@room", "", "volume", number(-most) + "dB"); // room above for what is lifted
        for (size_t i = 0; i < BANDS.size(); ++i)
            live(QStringLiteral("equalizer@b%1").arg(i), QStringLiteral("f=%1:t=o:w=1:").arg(BANDS[i]), "g", number(std::clamp(bands[qsizetype(i)].toDouble(), -15., 15.)));
    }
    if (how.value("night").toBool())                           // what is loud gets softer, then all of it louder
        plain("acompressor=threshold=0.03:ratio=5:attack=15:release=350:knee=6:makeup=3");
    const double gain = std::max(0., how.value("gain", 1).toDouble()) * std::pow(10, std::clamp(how.value("level").toDouble(), -24., 24.) / 20);
    if (std::abs(gain - 1) > 0.001)
        live("volume@gain", "", "volume", QString::number(gain, 'f', 4));
    if (gain > 1.001 || how.value("night").toBool())           // nothing goes over the top
        plain("alimiter=level=0:limit=0.95:attack=5:release=60");
    c.graph = graph.join(','), c.shape = shape.join(',');
    return c;
}

QVariantList Sound::presets() {
    const auto one = [](const char* id, const char* name, std::initializer_list<double> bands) {
        QVariantList b;
        for (const double v : bands)
            b << v;
        return QVariant(QVariantMap{{"id", id}, {"name", name}, {"bands", b}});
    };
    return {one("flat", "Flat", {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}), one("voice", "Voices", {-6, -5, -3, 0, 2, 4, 4, 3, 1, -1}), one("bass", "More Bass", {6, 6, 5, 3, 1, 0, 0, 0, 0, 0}),
            one("bright", "Brighter", {0, 0, 0, 0, 0, 0, 1, 3, 5, 6}), one("quiet", "Quiet Listening", {7, 5, 3, 1, 0, 0, 0, 1, 3, 5}), one("small", "Small Speakers", {-12, -6, 3, 4, 2, 0, 0, 1, 2, 2}),
            one("cinema", "Cinema", {4, 4, 2, 0, -1, 0, 1, 2, 3, 2}), one("rock", "Rock", {4, 3, 2, 0, -1, -1, 1, 2, 3, 3}), one("classical", "Classical", {0, 0, 0, 0, 0, 0, -1, -1, -2, -3})};
}
