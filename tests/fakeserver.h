#ifndef FAKESERVER_H
#define FAKESERVER_H

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QTcpServer>
#include <QUrl>

// Minimal HTTP/1.1 server on localhost that answers GET requests with
// canned responses, so tests never touch the real NS API.
class FakeServer : public QTcpServer
{
    Q_OBJECT
public:
    struct Response {
        int status = 200;
        QByteArray body;
        bool hang = false;  // never answer, to exercise timeouts
    };

    explicit FakeServer(QObject *parent = 0);

    QUrl baseUrl() const;
    void route(const QString &path, const Response &response);
    void routeFile(const QString &path, const QString &sampleFile, int status = 200);

    QList<QUrl> requests() const;
    QList<QByteArray> apiKeys() const;

private:
    void onNewConnection();
    void onReadyRead();

    QHash<QString, Response> m_routes;
    QHash<QTcpSocket *, QByteArray> m_buffers;
    QList<QUrl> m_requests;
    QList<QByteArray> m_apiKeys;
};

#endif // FAKESERVER_H
