#ifndef NSCLIENT_H
#define NSCLIENT_H

#include "nstypes.h"

#include <QObject>
#include <QUrl>
#include <QUrlQuery>

class QNetworkAccessManager;
class QNetworkReply;

struct TripQuery
{
    QString fromStation;
    QString toStation;
    QString viaStation;
    QDateTime dateTime;          // invalid: now
    bool searchForArrival = false;
    QString context;             // scroll context for earlier/later pages
};

// Thin client for the NS Reisinformatie API. One request per call; results
// arrive through the *Ready signals, failures through requestFailed.
class NsClient : public QObject
{
    Q_OBJECT
public:
    enum RequestType {
        StationsRequest,
        DeparturesRequest,
        TripsRequest,
        DisruptionsRequest,
        FacilitiesRequest
    };
    Q_ENUM(RequestType)

    enum PageDirection {
        NewSearch,
        EarlierPage,
        LaterPage
    };
    Q_ENUM(PageDirection)

    static const char *defaultBaseUrl();

    explicit NsClient(QObject *parent = 0);

    QUrl baseUrl() const;
    void setBaseUrl(const QUrl &url);

    QString apiKey() const;
    void setApiKey(const QString &key);

    int timeout() const;
    void setTimeout(int milliseconds);

    void fetchStations();
    void fetchDepartures(const QString &stationCode);
    void fetchTrips(const TripQuery &query, PageDirection direction = NewSearch);
    void fetchDisruptions(const QString &stationCode);
    void fetchFacilities(const QString &stationCode);

    // The Places API lives next to the reisinformatie API on the gateway;
    // for other base URLs (fake servers) it is served from the same base.
    QUrl placesBaseUrl() const;

signals:
    void stationsReady(const QList<Station> &stations, const QByteArray &rawJson);
    void departuresReady(const QString &stationCode, const QList<Departure> &departures);
    void tripsReady(const TripsResult &result, NsClient::PageDirection direction);
    void disruptionsReady(const QString &stationCode, const QList<Disruption> &disruptions);
    void facilitiesReady(const QString &stationCode, const QList<Facility> &facilities);
    void requestFailed(NsClient::RequestType request, const QString &message, int httpStatus);
    // Also emitted (after requestFailed) when a departures request fails.
    void departuresFailed(const QString &stationCode, const QString &message);

private:
    QNetworkReply *get(const QString &path, const QUrlQuery &query);
    QNetworkReply *get(const QUrl &base, const QString &path, const QUrlQuery &query);
    bool takeBody(QNetworkReply *reply, RequestType type, QByteArray *body);
    void fail(RequestType type, const QString &message, int status);

    QNetworkAccessManager *m_nam;
    QUrl m_baseUrl;
    QString m_apiKey;
    int m_timeout;
    QString m_lastError;
};

#endif // NSCLIENT_H
