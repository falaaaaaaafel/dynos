// How loud sound is, measured on its samples, and the filters that shape what is heard.
//
// RMS is the root of the mean square, in dB below full scale (a full square wave has 0, a full sine −3). The true peak is what the
// curve between the samples reaches: they are interpolated four times as fine (ITU-R BS.1770, annex 2). Loudness is the
// same recommendation: K-weighted, in steps of 100 ms, gated at −70 LUFS and at 10 LU below the mean of the rest.
#pragma once
#include <QByteArray>
#include <QString>
#include <QVariant>
#include <array>
#include <functional>
#include <vector>

namespace Sound {
    inline constexpr double SILENCE = -120;                    // dB: nothing
    inline constexpr int    RATE    = 48000;                   // what the weighting is made for

    struct Level {
        double rms = SILENCE, peak = SILENCE, truePeak = SILENCE;
    };

    class Meter {
      public:
        Meter(int channels, double step, std::function<void(const Level&)> said); // `said` after each `step` seconds
        void   feed(const float* samples, qsizetype frames);   // interleaved
        void   finish();                                       // what is left of the last step
        double loudness() const;                               // of all so far, in LUFS
        double loudest() const { return m_most; }              // true peak, dB

      private:
        static constexpr int TAPS = 12;
        struct Voice {
            std::array<double, 4>        weight{};             // the state of the two filters
            std::array<double, TAPS * 2> past{};               // twice the same, so that a window is in one piece
            int                          at = 0;
        };
        void                                m_done();
        int                                 m_channels;
        qsizetype                           m_step, m_count = 0, m_tenth = 0;
        std::function<void(const Level&)>   m_said;
        std::vector<Voice>                  m_voices;
        double                              m_square = 0, m_peak = 0, m_true = 0, m_most = SILENCE, m_weighted = 0;
        std::vector<double>                 m_tenths;          // weighted mean squares of 100 ms
    };

    // The loudness of a whole film over its time.
    struct Curve {
        double     step = 0.02;                                // seconds
        QByteArray rms, peak;                                  // each step in a byte, see byteOf
        double     loudness = SILENCE, loudest = SILENCE;
        bool       empty() const { return rms.isEmpty(); }
        double     length() const { return step * double(rms.size()); }
        Level      between(double from, double to) const;      // the mean of the RMS, the highest of the peaks
        QByteArray packed() const;
        static Curve unpacked(const QByteArray& data);         // empty if it is something else
    };
    quint8 byteOf(double dB);                                  // −96 … +6 dB in steps of 0.4
    double ofByte(quint8 b);
    double decibels(double ratio);                             // of an amplitude
    double share(double dB, double floor = -60);               // 0 … 1, for drawing: even steps for even dB

    // ---- filters ------------------------------------------------------------------------------------------------------
    inline constexpr std::array<int, 10> BANDS{31, 62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};
    struct Word { QString target, command, argument; };        // changes a filter while it runs
    struct Chain {
        QString     graph;                                     // for libavfilter; empty: nothing to do
        QString     shape;                                     // the same without its numbers
        QList<Word> words;
    };
    // `how`: gain (1: as it is), bands ([10 × dB]), night, mix ("", mono, left, right, swap, voices), level (dB for an even loudness)
    Chain        chain(const QVariantMap& how, int channels);
    QVariantList presets();                                    // [{ id, name, bands }]
}
