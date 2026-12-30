// One window's player: what is open and what comes next, where it is in time, its tracks, its sound and its picture.
// QML gives orders to it, and shows what it says.
#pragma once
#include "Engine.hpp"
#include "Film.hpp"
#include "Lists.hpp"
#include "Sound.hpp"
#include <QElapsedTimer>
#include <QHash>
#include <QTemporaryDir>
#include <QTimer>
#include <QVariant>
#include <qqmlregistration.h>

class Cutter;
class Memory;

class Player : public QObject {
    Q_OBJECT
    // what is open
    Q_PROPERTY(QString path READ path NOTIFY fileChanged)
    Q_PROPERTY(QString title READ title NOTIFY fileChanged)
    Q_PROPERTY(QString artist READ artist NOTIFY fileChanged)
    Q_PROPERTY(bool open READ open NOTIFY fileChanged)         // it can be played
    Q_PROPERTY(bool film READ film NOTIFY fileChanged)         // there are pictures that move
    Q_PROPERTY(bool cover READ cover NOTIFY fileChanged)       // a picture beside the sound
    Q_PROPERTY(bool remote READ remote NOTIFY fileChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY fileChanged)
    Q_PROPERTY(QString trouble READ trouble NOTIFY fileChanged)
    Q_PROPERTY(QSize natural READ natural NOTIFY naturalChanged) // of the picture, as it is seen
    Q_PROPERTY(double rate READ rate NOTIFY fileChanged)       // pictures per second
    Q_PROPERTY(double resumed READ resumed NOTIFY fileChanged) // it began here, because one stopped here; 0: at the start
    // the playlist
    Q_PROPERTY(QVariantList list READ list NOTIFY listChanged)
    Q_PROPERTY(int index READ index NOTIFY listChanged)
    Q_PROPERTY(QString loop MEMBER m_loop WRITE setLoop NOTIFY modeChanged) // "", one, all
    Q_PROPERTY(bool shuffle MEMBER m_shuffle WRITE setShuffle NOTIFY modeChanged)
    Q_PROPERTY(bool hasNext READ hasNext NOTIFY listChanged)
    // time
    Q_PROPERTY(double at READ at NOTIFY atChanged)
    Q_PROPERTY(double length READ length NOTIFY lengthChanged)
    Q_PROPERTY(double speed READ speed WRITE setSpeed NOTIFY speedChanged)
    Q_PROPERTY(bool backwards READ backwards NOTIFY speedChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(bool ended READ ended NOTIFY playingChanged)
    Q_PROPERTY(bool waiting READ waiting NOTIFY playingChanged) // for the network
    Q_PROPERTY(double a READ a NOTIFY repeatChanged)           // A–B repeat; −1: not set
    Q_PROPERTY(double b READ b NOTIFY repeatChanged)
    Q_PROPERTY(QVariantList chapters READ chapters NOTIFY tracksChanged) // [{title, time}]
    Q_PROPERTY(int chapter READ chapter NOTIFY chapterChanged)
    // tracks: [{id, name, detail, on}]
    Q_PROPERTY(QVariantList voices READ voices NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList words READ words NOTIFY tracksChanged)
    Q_PROPERTY(int word2 READ word2 NOTIFY tracksChanged)      // second subtitles; 0: none
    // how it sounds and looks
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged) // 0 … 2; above 1 it is limited
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY volumeChanged)
    Q_PROPERTY(QVariantMap sound READ sound NOTIFY soundChanged)       // bands, preset, night, mix, delay
    Q_PROPERTY(QVariantMap picture READ picture NOTIFY pictureChanged) // brightness … crop, see PICTURE in Player.cpp
    Q_PROPERTY(QVariantMap lettering READ lettering NOTIFY letteringChanged) // of the subtitles
    Q_PROPERTY(QVariantList facts READ facts NOTIFY factsChanged)      // [{title, rows: [[name, value]]}], while `inspecting`
    Q_PROPERTY(bool inspecting READ inspecting WRITE setInspecting NOTIFY factsChanged)
    Q_PROPERTY(bool resumes MEMBER m_resumes NOTIFY modeChanged) // a film goes on where it was left
    Q_PROPERTY(bool real READ real CONSTANT)                   // false: the stand-in plays
    Q_PROPERTY(Cutter* cutter READ cutter CONSTANT)
  public:
    explicit Player(Memory* memory = nullptr, QObject* parent = nullptr);
    ~Player() override;
    Engine* engine() const { return m_engine; }
    Cutter* cutter() const { return m_cutter; }
    bool    real() const { return m_engine->real(); }

    QString      path() const { return m_path; }
    QString      title() const;
    QString      artist() const { return m_meta.value("artist").toString(); }
    bool         open() const { return m_open; }
    bool         film() const { return m_open && m_film; }
    bool         cover() const { return m_open && m_cover; }
    bool         remote() const;
    bool         loading() const { return m_loading; }
    QString      trouble() const { return m_trouble; }
    QSize        natural() const { return m_natural; }
    double       rate() const { return m_rate; }
    double       resumed() const { return m_resumed; }
    QVariantList list() const;
    int          index() const { return m_index; }
    bool         hasNext() const { return next(1) >= 0; }
    double       at() const { return m_at; }
    double       length() const { return m_length; }
    double       speed() const { return m_speed; }
    bool         backwards() const { return m_direction < 0; }
    bool         playing() const { return m_open && !m_paused; }
    bool         ended() const { return m_ended; }
    bool         waiting() const { return m_waiting; }
    double       a() const { return m_a; }
    double       b() const { return m_b; }
    QVariantList chapters() const { return m_chapters; }
    int          chapter() const { return m_chapter; }
    QVariantList voices() const { return m_voices; }
    QVariantList words() const { return m_words; }
    int          word2() const { return m_word2; }
    double       volume() const { return m_volume; }
    bool         muted() const { return m_muted; }
    QVariantMap  sound() const { return m_sound; }
    QVariantMap  picture() const { return m_picture; }
    QVariantMap  lettering() const { return m_lettering; }
    QVariantList facts() const;
    bool         inspecting() const { return m_inspecting; }

    void setLoop(const QString& how);
    void setShuffle(bool on);
    void setSpeed(double s);
    void setVolume(double v);
    void setMuted(bool on);
    void setInspecting(bool on);

    // files, folders, playlists and addresses; what is a subtitle goes to the film that is open
    Q_INVOKABLE void    load(const QStringList& what, bool play = true, int first = 0);
    Q_INVOKABLE void    add(const QStringList& what, int at = -1); // behind the others
    Q_INVOKABLE void    pick(int index, bool play = true);
    Q_INVOKABLE void    drop(int index);                       // out of the list
    Q_INVOKABLE void    shift(int from, int to);
    Q_INVOKABLE void    step(int by);                          // the next one, or the one before
    Q_INVOKABLE bool    saveList(const QString& path) const;
    Q_INVOKABLE void    close();

    Q_INVOKABLE void    play(bool on);
    Q_INVOKABLE void    toggle() { play(!playing()); }
    Q_INVOKABLE void    shuttle(int way);                      // J K L: −1, 0, 1
    Q_INVOKABLE void    go(double to, bool exact = true);
    Q_INVOKABLE void    jump(double by) { go(m_at + by); }
    Q_INVOKABLE void    frame(int by);
    Q_INVOKABLE void    goChapter(int by);
    Q_INVOKABLE void    mark(const QString& which, double at = -1); // "a", "b", or "" to end it
    Q_INVOKABLE double  timeOf(const QString& text) const;     // what is typed as a time; −1: it is none

    Q_INVOKABLE void    useVoice(int id);                      // 0: none
    Q_INVOKABLE void    useWord(int id);
    Q_INVOKABLE void    useWord2(int id);
    Q_INVOKABLE void    addWords(const QString& path);
    Q_INVOKABLE void    setSound(const QString& name, const QVariant& value);
    Q_INVOKABLE void    setPicture(const QString& name, const QVariant& value);
    Q_INVOKABLE void    setLettering(const QString& name, const QVariant& value);
    Q_INVOKABLE void    resetPicture();
    Q_INVOKABLE void    rotate(int by);
    Q_INVOKABLE QImage  still();                               // the picture that is seen, as large as in the film
    Q_INVOKABLE void    recall(const QVariantMap& settings);   // sound, picture and lettering of last time
    Q_INVOKABLE void    remember();                            // where it is now
    Q_INVOKABLE static QVariantList presets() { return Sound::presets(); }
    Q_INVOKABLE static QVariantList bandNames();

    QString             picturePath() const { return m_art; }  // a small picture of it, for the island
    void                setPicturePath(const QString& p) { m_art = p; emit fileChanged(); }
    Q_INVOKABLE void ready(bool works);                        // there is a place for the pictures

    static QStringList  known(const QStringList& what, QStringList* words = nullptr); // folders and playlists opened up
    bool                isPrivate = false;
    static inline QString folder;                              // where the shaders are

  signals:
    void fileChanged();
    void naturalChanged();
    void listChanged();
    void modeChanged();
    void atChanged();
    void lengthChanged();
    void speedChanged();
    void playingChanged();
    void repeatChanged();
    void chapterChanged();
    void tracksChanged();
    void volumeChanged();
    void soundChanged();
    void pictureChanged();
    void letteringChanged();
    void factsChanged();
    void jumped(double to);                                    // not by playing: for those who follow the time themselves
    void opened();
    void said(const QString& text);                            // a short word for the user

  private:
    void         heard(const QString& name, const QVariant& value);
    void         arrange();
    void         nameChapter();
    void         begin();                                      // loads what is at m_index
    void         over(const QString& why);
    void         tracks(const QVariantList& all);
    void         shape();                                      // m_natural
    void         applySound(bool whole = false);
    void         applyGain();
    void         applySpeed();
    void         applyPiece();
    void         turnAround(int way);
    void         applyPicture(const QString& name);
    void         applyLettering(const QString& name);
    int          next(int by) const;
    void         mix();                                        // a new order for shuffle
    double       filmTime(double engine) const;                // between the time of the edited film and that of the engine
    double       engineTime(double film) const;
    void         reload();                                     // the edited film has changed

    Memory*      m_memory;
    Engine*      m_engine;
    Cutter*      m_cutter;
    QList<Entry> m_list;
    QList<int>   m_order;                                      // for shuffle
    int          m_index = -1;
    QString      m_loop, m_path, m_trouble, m_art;
    bool         m_resumes = true, m_shuffle = false, m_ready = false, m_open = false, m_film = false, m_cover = false, m_loading = false, m_playNext = true;
    QSize        m_natural, m_raw;
    double       m_rate = 0, m_resumed = 0;
    QVariantMap  m_meta, m_video, m_audio;
    double       m_at = 0, m_length = 0, m_speed = 1, m_a = -1, m_b = -1;
    bool         m_paused = false, m_ended = false, m_waiting = false, m_muted = false, m_inspecting = false, m_watched = false;
    int          m_chapter = -1, m_word2 = 0, m_piece = -1;
    QVariantList m_chapters, m_signs, m_voices, m_words;       // m_signs: the chapters as the file has them
    double       m_volume = 1, m_applied = -1;
    QVariantMap  m_sound, m_picture, m_lettering;
    int          m_channels = 2;                               // of the last sound that was heard
    QString      m_chain, m_graph;                             // the shape of the filters that run, and all of what new ones are made from
    QString      m_crop, m_loaded, m_ownSound;                 // what the engine was told last
    int          m_direction = 1, m_failed = 0, m_choseVoice = -1, m_choseWord = -1;
    QStringList  m_shaders;
    QStringList  m_later;                                      // subtitles for the film that is being opened
    QStringList  m_wordFiles;                                  // subtitles that lie beside the film: the engine forgets them with every edit
    QString      m_wordFile;                                   // the one of them that is shown
    QHash<QString, QString> m_moved;                           // with the times of the edited film -> the file they are from
    std::unique_ptr<QTemporaryDir> m_scratch;
    void         putWords(const QString& file, bool shown);
    bool         m_scrubbing = false;
    QTimer       m_scrub;
    double       m_late = -1;                                  // where it was sent while an edited film was being opened again: the engine hears nothing then
    bool         m_again = false;
    double       m_goal = -1;                                  // where it goes, until the engine says that it is there
    QElapsedTimer m_since;
    QTimer       m_told;                                       // facts change often: they are told twice a second
    friend class Cutter;
};
