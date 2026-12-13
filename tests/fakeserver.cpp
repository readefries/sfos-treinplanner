#include "fakeserver.h"

#include <QFile>
#include <QHostAddress>
#include <QTcpSocket>

FakeServer::FakeServer(QObject *parent)
    : QTcpServer(parent)
{
    connect(this, &QTcpServer::newConnection, this, &FakeServer::onNewConnection);
    listen(QHostAddress::LocalHost, 0);
}

QUrl FakeServer::baseUrl() const
{
    return QUrl(QStringLiteral("http://127.0.0.1:%1/reisinformatie-api").arg(serverPort()));
}

void FakeServer::route(const QString &path, const Response &response)
{
    // Paths are relative to the reisinformatie API unless they name another API.
    const bool otherApi = path.startsWith(QLatin1String("/places-api/"));
    m_routes.insert(otherApi ? path : QStringLiteral("/reisinformatie-api") + path, response);
}

void FakeServer::routeFile(const QString &path, const QString &sampleFile, int status)
{
    QFile file(QStringLiteral(SAMPLE_DATA_DIR "/") + sampleFile);
    if (!file.open(QIODevice::ReadOnly))
        qFatal("Missing sample file %s", qPrintable(file.fileName()));
    Response response;
    response.status = status;
    response.body = file.readAll();
    route(path, response);
}

QList<QUrl> FakeServer::requests() const { return m_requests; }
QList<QByteArray> FakeServer::apiKeys() const { return m_apiKeys; }

void FakeServer::onNewConnection()
{
    while (QTcpSocket *socket = nextPendingConnection()) {
        connect(socket, &QTcpSocket::readyRead, this, &FakeServer::onReadyRead);
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QObject::destroyed, this, [this, socket]() { m_buffers.remove(socket); });
    }
}

void FakeServer::onReadyRead()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    QByteArray &buffer = m_buffers[socket];
    buffer += socket->readAll();
    const int headerEnd = buffer.indexOf("\r\n\r\n");
    if (headerEnd < 0)
        return;

    const QList<QByteArray> lines = buffer.left(headerEnd).split('\n');
    buffer.clear();
    const QList<QByteArray> requestLine = lines.value(0).trimmed().split(' ');
    const QUrl url(QString::fromLatin1(requestLine.value(1)));
    m_requests << url;
    QByteArray apiKey;
    for (int i = 1; i < lines.size(); ++i) {
        const QByteArray line = lines.at(i).trimmed();
        if (line.toLower().startsWith("ocp-apim-subscription-key:"))
            apiKey = line.mid(line.indexOf(':') + 1).trimmed();
    }
    m_apiKeys << apiKey;

    Response response;
    if (m_routes.contains(url.path())) {
        response = m_routes.value(url.path());
    } else {
        response.status = 404;
        response.body = "{\"message\":\"Not found\"}";
    }
    if (response.hang)
        return;

    QByteArray reply = "HTTP/1.1 " + QByteArray::number(response.status) + " X\r\n"
            "Content-Type: application/json\r\n"
            "Connection: close\r\n"
            "Content-Length: " + QByteArray::number(response.body.size()) + "\r\n\r\n"
            + response.body;
    socket->write(reply);
    socket->disconnectFromHost();
}
