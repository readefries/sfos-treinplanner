#ifndef PLANNER_H
#define PLANNER_H

#include "nsclient.h"
#include "nsmodels.h"

#include <QObject>
#include <QVariantList>

// QML-facing facade: owns the client and the models, keeps settings
// (API key, recent trips) and the cached station list.
class Planner : public QObject
{
    Q_OBJECT
    Q_PROPERTY(StationModel *stations READ stations CONSTANT)
    Q_PROPERTY(DepartureModel *departures READ departures CONSTANT)
    Q_PROPERTY(TripModel *trips READ trips CONSTANT)
    Q_PROPERTY(DisruptionModel *disruptions READ disruptions CONSTANT)
    Q_PROPERTY(FacilityModel *facilities READ facilities CONSTANT)
    Q_PROPERTY(FavouritesModel *favouriteBoard READ favouriteBoard CONSTANT)
    Q_PROPERTY(QStringList favourites READ favourites NOTIFY favouritesChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged)
    Q_PROPERTY(QString apiKey READ apiKey WRITE setApiKey NOTIFY apiKeyChanged)
    Q_PROPERTY(bool hasApiKey READ hasApiKey NOTIFY apiKeyChanged)
    Q_PROPERTY(bool apiKeyFromEnvironment READ apiKeyFromEnvironment CONSTANT)
    Q_PROPERTY(bool stationsLoaded READ stationsLoaded NOTIFY stationsLoadedChanged)
    Q_PROPERTY(QString fromCode READ fromCode NOTIFY routeChanged)
    Q_PROPERTY(QString fromName READ fromName NOTIFY routeChanged)
    Q_PROPERTY(QString toCode READ toCode NOTIFY routeChanged)
    Q_PROPERTY(QString toName READ toName NOTIFY routeChanged)
    Q_PROPERTY(QString departuresStationCode READ departuresStationCode NOTIFY departuresStationChanged)
    Q_PROPERTY(QString departuresStationName READ departuresStationName NOTIFY departuresStationChanged)
    Q_PROPERTY(QString disruptionsStationCode READ disruptionsStationCode NOTIFY disruptionsStationChanged)
    Q_PROPERTY(QString disruptionsStationName READ disruptionsStationName NOTIFY disruptionsStationChanged)
    Q_PROPERTY(QVariantList recentTrips READ recentTrips NOTIFY recentTripsChanged)
    Q_PROPERTY(QString lastUpdated READ lastUpdated NOTIFY lastUpdatedChanged)
    Q_PROPERTY(QString coverTitle READ coverTitle NOTIFY coverChanged)
    Q_PROPERTY(QString coverText READ coverText NOTIFY coverChanged)

public:
    explicit Planner(QObject *parent = 0);

    NsClient *client() const;
    StationModel *stations() const;
    DepartureModel *departures() const;
    TripModel *trips() const;
    DisruptionModel *disruptions() const;
    FacilityModel *facilities() const;
    FavouritesModel *favouriteBoard() const;
    QStringList favourites() const;

    bool busy() const;
    QString errorString() const;
    QString apiKey() const;
    void setApiKey(const QString &key);
    bool hasApiKey() const;
    bool apiKeyFromEnvironment() const;
    bool stationsLoaded() const;
    QString fromCode() const;
    QString fromName() const;
    QString toCode() const;
    QString toName() const;
    QString departuresStationCode() const;
    QString departuresStationName() const;
    QString disruptionsStationCode() const;
    QString disruptionsStationName() const;
    QVariantList recentTrips() const;
    QString lastUpdated() const;
    QString coverTitle() const;
    QString coverText() const;

    QString stationsCachePath() const;
    QString exportDirectory() const;
    void setExportDirectory(const QString &dir);

    Q_INVOKABLE void loadStations(bool force = false);
    Q_INVOKABLE void searchStations(const QString &text);
    Q_INVOKABLE void setFrom(const QString &code, const QString &name);
    Q_INVOKABLE void setTo(const QString &code, const QString &name);
    Q_INVOKABLE void swapStations();
    Q_INVOKABLE void planTrip(const QVariant &dateTime = QVariant(), bool searchForArrival = false);
    Q_INVOKABLE void refreshTrips();
    Q_INVOKABLE void earlierTrips();
    Q_INVOKABLE void laterTrips();
    Q_INVOKABLE void loadDepartures(const QString &code, const QString &name);
    Q_INVOKABLE void refreshDepartures();
    Q_INVOKABLE void loadDisruptions(const QString &code, const QString &name);
    Q_INVOKABLE void clearError();
    Q_INVOKABLE QString stationName(const QString &code) const;
    // Writes the trip at the given row of the trip model as an .ics file and
    // returns its path, or an empty string on failure (errorString is set).
    Q_INVOKABLE QString exportTripToCalendar(int row);

    // Station details (names, nicknames, tracks, type, links); {} if unknown.
    Q_INVOKABLE QVariantMap stationInfo(const QString &code) const;
    Q_INVOKABLE void loadFacilities(const QString &code);

    Q_INVOKABLE bool isFavourite(const QString &code) const;
    Q_INVOKABLE void setFavourite(const QString &code, bool on);
    Q_INVOKABLE void toggleFavourite(const QString &code);
    Q_INVOKABLE void refreshFavourites();

signals:
    void busyChanged();
    void errorStringChanged();
    void apiKeyChanged();
    void stationsLoadedChanged();
    void routeChanged();
    void departuresStationChanged();
    void disruptionsStationChanged();
    void recentTripsChanged();
    void lastUpdatedChanged();
    void coverChanged();
    void favouritesChanged();

private:
    void beginRequest();
    void endRequest();
    void setError(const QString &message);
    void touchUpdated();
    void rememberTrip();
    void updateCover();
    bool ensureApiKey();
    bool loadStationsCache(bool acceptStale);
    void syncFavouriteBoard();

    void onStationsReady(const QList<Station> &stations, const QByteArray &raw);
    void onTripsReady(const TripsResult &result, NsClient::PageDirection direction);
    void onRequestFailed(NsClient::RequestType request, const QString &message, int status);

    NsClient *m_client;
    StationModel *m_stations;
    DepartureModel *m_departures;
    TripModel *m_trips;
    DisruptionModel *m_disruptions;
    FacilityModel *m_facilities;
    FavouritesModel *m_board;
    NsClient *m_boardClient;
    QStringList m_favourites;

    int m_pending;
    bool m_stationsLoaded;
    bool m_stationsRequested;
    bool m_keyFromEnv;
    QString m_error;
    QString m_fromCode, m_fromName, m_toCode, m_toName;
    QString m_depCode, m_depName, m_disCode, m_disName;
    QString m_lastUpdated;
    QString m_coverTitle, m_coverText;
    TripQuery m_lastQuery;
    QString m_earlierContext, m_laterContext;
    QVariantList m_recent;
    QString m_exportDir;
};

#endif // PLANNER_H
