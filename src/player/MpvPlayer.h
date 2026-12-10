#pragma once

#include "Player.h"

#include <QHash>

struct mpv_handle;

class MpvPlayer : public Player
{
    Q_OBJECT
public:
    // cacheDir holds mpv's on-disk stream cache. extraOptions are for tests (ao=null).
    explicit MpvPlayer(const QString &cacheDir, const QHash<QByteArray, QByteArray> &extraOptions = {},
                       QObject *parent = nullptr);
    ~MpvPlayer() override;

    void setAuthHeader(const QByteArray &name, const QByteArray &value) override;
    void load(const QList<QUrl> &urls, int index, double position, bool paused) override;
    void update(const QList<QUrl> &urls, int index) override;
    void setRepeat(Repeat repeat) override;
    void setPaused(bool paused) override;
    void seek(double seconds) override;
    void jump(int index) override;
    void stop() override;
    QList<AudioDevice> devices() const override;
    void setDevice(const QString &name) override;
    void setEq(const Eq &eq) override;
    void setGain(double decibels) override;

private:
    Q_INVOKABLE void drain();
    void command(std::initializer_list<QByteArray> args, quint64 reply = 0);

    mpv_handle *m_mpv = nullptr;
    bool m_loaded = false;   // a queue has started: going idle means it ended
    bool m_stopped = false;  // stopped after a failure: ignore what mpv still reports
    bool m_resetStart = false;
    int m_updates = 0;       // commands of queue updates that mpv has not answered yet
    quint64 m_batch = 1;     // marks those commands; a new one with every load
    int m_index = -1;        // where the queue was last said to be: loaded, jumped to, or reported
    int m_reported = -1;     // the position last passed on
    QList<QUrl> m_urls;      // the queue as mpv has it
    void reportIndex();
    double m_lastPosition = -1;
};
