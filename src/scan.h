#pragma once
#include "core.h"
#include <QtNetwork/QTcpSocket>

// Asks the installed browser itself: starts it without a window, with an empty temporary profile and without a way to the network,
// and reads all settings with their defaults. "probe" adds our settings of the real profile, so the answer shows what the browser makes of them.
class Scan : public QObject {
    Q_OBJECT
public:
    Scan(const Profile &p, const QByteArray &probe, QObject *parent = nullptr);
    ~Scan() override;
    void start();
    QMap<QString, Known> known;
    Prefs effective;
    QString version;
signals:
    void finished(const QString &error);
private:
    void answer();
    void send(const QString &command, const QJsonObject &args);
    void ask();
    void end(const QString &error);
    Profile m_profile;
    QByteArray m_probe, m_buf;
    QTemporaryDir m_dir;
    QProcess m_proc;
    QTcpSocket m_sock;
    QTimer m_try, m_limit;
    int m_port = 0, m_id = 0, m_last = -1, m_step = 0;
    bool m_over = false;
};
