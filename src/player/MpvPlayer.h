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
    void setPaused(bool paused) override;
    void seek(double seconds) override;
    void jump(int index) override;
    void stop() override;

private:
    Q_INVOKABLE void drain();
    void command(std::initializer_list<QByteArray> args);

    mpv_handle *m_mpv = nullptr;
    bool m_loaded = false;   // a queue has started: going idle means it ended
    bool m_stopped = false;  // stopped after a failure: ignore what mpv still reports
    bool m_resetStart = false;
    double m_lastPosition = -1;
};
