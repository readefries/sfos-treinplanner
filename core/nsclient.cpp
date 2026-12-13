#include "nsclient.h"
#include "nsparser.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>

namespace {
const char kTimedOutProperty[] = "nsTimedOut";
}

const char *NsClient::defaultBaseUrl()
{
    return "https://gateway.apiportal.ns.nl/reisinformatie-api";
}

NsClient::NsClient(QObject *parent)
    : QObject(parent)
    , m_nam(new QNetworkAccessManager(this))
    , m_baseUrl(QString::fromLatin1(defaultBaseUrl()))
    , m_timeout(15000)
{
    qRegisterMetaType<QList<Station> >();
    qRegisterMetaType<QList<Departure> >();
    qRegisterMetaType<TripsResult>();
    qRegisterMetaType<QList<Disruption> >();
    qRegisterMetaType<QList<Facility> >();
    qRegisterMetaType<NsClient::RequestType>();
    qRegisterMetaType<NsClient::PageDirection>();
}

QUrl NsClient::baseUrl() const { return m_baseUrl; }
void NsClient::setBaseUrl(const QUrl &url) { m_baseUrl = url; }
QString NsClient::apiKey() const { return m_apiKey; }
void NsClient::setApiKey(const QString &key) { m_apiKey = key.trimmed(); }
int NsClient::timeout() const { return m_timeout; }
void NsClient::setTimeout(int milliseconds) { m_timeout = milliseconds; }

QUrl NsClient::placesBaseUrl() const
{
    QUrl url(m_baseUrl);
    QString path = url.path();
    const QString api = QStringLiteral("/reisinformatie-api");
    if (path.endsWith(QLatin1Char('/')))
        path.chop(1);
    if (path.endsWith(api)) {
        path.chop(api.size());
        url.setPath(path + QStringLiteral("/places-api"));
    }
    return url;
}

QNetworkReply *NsClient::get(const QString &path, const QUrlQuery &query)
{
    return get(m_baseUrl, path, query);
}

QNetworkReply *NsClient::get(const QUrl &base, const QString &path, const QUrlQuery &query)
{
    QUrl url(base);
    QString basePath = url.path();
    if (basePath.endsWith(QLatin1Char('/')))
        basePath.chop(1);
    url.setPath(basePath + path);
    url.setQuery(query);

    QNetworkRequest request(url);
    request.setRawHeader("Ocp-Apim-Subscription-Key", m_apiKey.toUtf8());
    request.setRawHeader("Accept", "application/json");
    request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);

    QNetworkReply *reply = m_nam->get(request);
    QTimer *timer = new QTimer(reply);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, reply, [reply]() {
        reply->setProperty(kTimedOutProperty, true);
        reply->abort();
    });
    timer->start(m_timeout);
    return reply;
}

void NsClient::fail(RequestType type, const QString &message, int status)
{
    m_lastError = message;
    emit requestFailed(type, message, status);
}

bool NsClient::takeBody(QNetworkReply *reply, RequestType type, QByteArray *body)
{
    reply->deleteLater();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    *body = reply->isOpen() ? reply->readAll() : QByteArray();

    if (reply->property(kTimedOutProperty).toBool()) {
        fail(type, tr("The NS server did not respond in time."), 0);
        return false;
    }
    if (status == 401 || status == 403) {
        fail(type, tr("The NS API key is missing or invalid. Set it in Settings."), status);
        return false;
    }
    if (status == 429) {
        fail(type, tr("Too many requests. Try again in a minute."), status);
        return false;
    }
    if (reply->error() != QNetworkReply::NoError || status >= 400) {
        QString message = NsParser::parseErrorMessage(*body);
        if (message.isEmpty())
            message = status > 0 ? tr("NS server error (HTTP %1).").arg(status) : reply->errorString();
        fail(type, message, status);
        return false;
    }
    return true;
}

void NsClient::fetchStations()
{
    QNetworkReply *reply = get(QStringLiteral("/api/v2/stations"), QUrlQuery());
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        QByteArray body;
        if (!takeBody(reply, StationsRequest, &body))
            return;
        QString error;
        const QList<Station> stations = NsParser::parseStations(body, &error);
        if (!error.isEmpty()) {
            fail(StationsRequest, error, 200);
            return;
        }
        emit stationsReady(stations, body);
    });
}

void NsClient::fetchDepartures(const QString &stationCode)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("station"), stationCode);
    QNetworkReply *reply = get(QStringLiteral("/api/v2/departures"), query);
    connect(reply, &QNetworkReply::finished, this, [this, reply, stationCode]() {
        QByteArray body;
        if (!takeBody(reply, DeparturesRequest, &body)) {
            emit departuresFailed(stationCode, m_lastError);
            return;
        }
        QString error;
        const QList<Departure> departures = NsParser::parseDepartures(body, &error);
        if (!error.isEmpty()) {
            fail(DeparturesRequest, error, 200);
            emit departuresFailed(stationCode, error);
            return;
        }
        emit departuresReady(stationCode, departures);
    });
}

void NsClient::fetchTrips(const TripQuery &tripQuery, PageDirection direction)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("fromStation"), tripQuery.fromStation);
    query.addQueryItem(QStringLiteral("toStation"), tripQuery.toStation);
    if (!tripQuery.viaStation.isEmpty())
        query.addQueryItem(QStringLiteral("viaStation"), tripQuery.viaStation);
    if (tripQuery.dateTime.isValid()) {
        // '+' in the offset must be percent-encoded or the server reads a space.
        QString dateTime = NsParser::formatDateTime(tripQuery.dateTime);
        dateTime.replace(QLatin1Char('+'), QLatin1String("%2B"));
        query.addQueryItem(QStringLiteral("dateTime"), dateTime);
    }
    if (tripQuery.searchForArrival)
        query.addQueryItem(QStringLiteral("searchForArrival"), QStringLiteral("true"));
    if (!tripQuery.context.isEmpty())
        query.addQueryItem(QStringLiteral("context"), QString::fromLatin1(QUrl::toPercentEncoding(tripQuery.context)));
    query.addQueryItem(QStringLiteral("lang"), QStringLiteral("nl"));

    QNetworkReply *reply = get(QStringLiteral("/api/v3/trips"), query);
    connect(reply, &QNetworkReply::finished, this, [this, reply, direction]() {
        QByteArray body;
        if (!takeBody(reply, TripsRequest, &body))
            return;
        QString error;
        const TripsResult result = NsParser::parseTrips(body, &error);
        if (!error.isEmpty()) {
            fail(TripsRequest, error, 200);
            return;
        }
        emit tripsReady(result, direction);
    });
}

void NsClient::fetchDisruptions(const QString &stationCode)
{
    const QString path = QStringLiteral("/api/v3/disruptions/station/")
            + QString::fromLatin1(QUrl::toPercentEncoding(stationCode));
    QNetworkReply *reply = get(path, QUrlQuery());
    connect(reply, &QNetworkReply::finished, this, [this, reply, stationCode]() {
        QByteArray body;
        if (!takeBody(reply, DisruptionsRequest, &body))
            return;
        QString error;
        const QList<Disruption> disruptions = NsParser::parseDisruptions(body, &error);
        if (!error.isEmpty()) {
            fail(DisruptionsRequest, error, 200);
            return;
        }
        emit disruptionsReady(stationCode, disruptions);
    });
}

void NsClient::fetchFacilities(const QString &stationCode)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("station_code"), stationCode);
    query.addQueryItem(QStringLiteral("lang"), QStringLiteral("nl"));
    query.addQueryItem(QStringLiteral("limit"), QStringLiteral("100"));
    QNetworkReply *reply = get(placesBaseUrl(), QStringLiteral("/v2/places"), query);
    connect(reply, &QNetworkReply::finished, this, [this, reply, stationCode]() {
        QByteArray body;
        if (!takeBody(reply, FacilitiesRequest, &body))
            return;
        QString error;
        const QList<Facility> facilities = NsParser::parsePlaces(body, &error);
        if (!error.isEmpty()) {
            fail(FacilitiesRequest, error, 200);
            return;
        }
        emit facilitiesReady(stationCode, facilities);
    });
}
