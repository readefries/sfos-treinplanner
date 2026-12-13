#include "planner.h"
#include "icswriter.h"
#include "nsparser.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

namespace {
const int kMaxRecentTrips = 6;
const int kStationsCacheDays = 7;
}

Planner::Planner(QObject *parent)
    : QObject(parent)
    , m_client(new NsClient(this))
    , m_stations(new StationModel(this))
    , m_departures(new DepartureModel(this))
    , m_trips(new TripModel(this))
    , m_disruptions(new DisruptionModel(this))
    , m_facilities(new FacilityModel(this))
    , m_board(new FavouritesModel(this))
    , m_boardClient(new NsClient(this))
    , m_pending(0)
    , m_stationsLoaded(false)
    , m_stationsRequested(false)
    , m_keyFromEnv(false)
{
    const QByteArray envKey = qgetenv("NSAPI_KEY");
    QSettings settings;
    if (!envKey.trimmed().isEmpty()) {
        m_keyFromEnv = true;
        m_client->setApiKey(QString::fromUtf8(envKey));
    } else {
        m_client->setApiKey(settings.value(QStringLiteral("apiKey")).toString());
    }
    const QByteArray envUrl = qgetenv("NSAPI_BASE_URL");
    if (!envUrl.isEmpty())
        m_client->setBaseUrl(QUrl(QString::fromUtf8(envUrl)));
    m_boardClient->setBaseUrl(m_client->baseUrl());
    m_boardClient->setApiKey(m_client->apiKey());

    m_fromCode = settings.value(QStringLiteral("route/fromCode")).toString();
    m_fromName = settings.value(QStringLiteral("route/fromName")).toString();
    m_toCode = settings.value(QStringLiteral("route/toCode")).toString();
    m_toName = settings.value(QStringLiteral("route/toName")).toString();
    m_recent = settings.value(QStringLiteral("recentTrips")).toList();
    m_favourites = settings.value(QStringLiteral("favourites")).toStringList();
    m_stations->setFavourites(m_favourites);
    syncFavouriteBoard();

    connect(m_boardClient, &NsClient::departuresReady, m_board, &FavouritesModel::setDepartures);
    connect(m_boardClient, &NsClient::departuresFailed, m_board, &FavouritesModel::setError);
    connect(m_client, &NsClient::facilitiesReady, this,
            [this](const QString &code, const QList<Facility> &facilities) {
        if (code != m_facilities->stationCode())
            return;
        m_facilities->setFacilities(facilities);
        m_facilities->setState(code, false, QString());
    });

    connect(m_client, &NsClient::stationsReady, this, &Planner::onStationsReady);
    connect(m_client, &NsClient::tripsReady, this, &Planner::onTripsReady);
    connect(m_client, &NsClient::requestFailed, this, &Planner::onRequestFailed);
    connect(m_client, &NsClient::departuresReady, this,
            [this](const QString &code, const QList<Departure> &departures) {
        if (code == m_depCode) {
            m_departures->setDepartures(departures);
            touchUpdated();
        }
        endRequest();
    });
    connect(m_client, &NsClient::disruptionsReady, this,
            [this](const QString &code, const QList<Disruption> &disruptions) {
        if (code == m_disCode)
            m_disruptions->setDisruptions(disruptions);
        endRequest();
    });
}

NsClient *Planner::client() const { return m_client; }
StationModel *Planner::stations() const { return m_stations; }
DepartureModel *Planner::departures() const { return m_departures; }
TripModel *Planner::trips() const { return m_trips; }
DisruptionModel *Planner::disruptions() const { return m_disruptions; }
FacilityModel *Planner::facilities() const { return m_facilities; }
FavouritesModel *Planner::favouriteBoard() const { return m_board; }
QStringList Planner::favourites() const { return m_favourites; }
bool Planner::busy() const { return m_pending > 0; }
QString Planner::errorString() const { return m_error; }
QString Planner::apiKey() const { return m_client->apiKey(); }
bool Planner::hasApiKey() const { return !m_client->apiKey().isEmpty(); }
bool Planner::apiKeyFromEnvironment() const { return m_keyFromEnv; }
bool Planner::stationsLoaded() const { return m_stationsLoaded; }
QString Planner::fromCode() const { return m_fromCode; }
QString Planner::fromName() const { return m_fromName; }
QString Planner::toCode() const { return m_toCode; }
QString Planner::toName() const { return m_toName; }
QString Planner::departuresStationCode() const { return m_depCode; }
QString Planner::departuresStationName() const { return m_depName; }
QString Planner::disruptionsStationCode() const { return m_disCode; }
QString Planner::disruptionsStationName() const { return m_disName; }
QVariantList Planner::recentTrips() const { return m_recent; }
QString Planner::lastUpdated() const { return m_lastUpdated; }
QString Planner::coverTitle() const { return m_coverTitle; }
QString Planner::coverText() const { return m_coverText; }

void Planner::setApiKey(const QString &key)
{
    if (key.trimmed() == m_client->apiKey())
        return;
    m_client->setApiKey(key);
    m_boardClient->setApiKey(key);
    if (!m_keyFromEnv) {
        QSettings settings;
        settings.setValue(QStringLiteral("apiKey"), m_client->apiKey());
    }
    clearError();
    emit apiKeyChanged();
    if (!m_stationsLoaded)
        loadStations(false);
}

QString Planner::stationsCachePath() const
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
            + QStringLiteral("/stations.json");
}

QVariantMap Planner::stationInfo(const QString &code) const
{
    QVariantMap m;
    const Station *s = m_stations->findByCode(code);
    if (!s)
        return m;
    m.insert(QStringLiteral("code"), s->code);
    m.insert(QStringLiteral("name"), s->name);
    m.insert(QStringLiteral("mediumName"), s->mediumName);
    m.insert(QStringLiteral("shortName"), s->shortName);
    m.insert(QStringLiteral("synonyms"), s->synonyms);
    m.insert(QStringLiteral("aliases"), stationAliases(s->code));
    m.insert(QStringLiteral("country"), s->country);
    m.insert(QStringLiteral("uicCode"), s->uicCode);
    m.insert(QStringLiteral("lat"), s->lat);
    m.insert(QStringLiteral("lng"), s->lng);
    m.insert(QStringLiteral("stationType"), s->stationType);
    m.insert(QStringLiteral("stationTypeText"), stationTypeText(s->stationType));
    m.insert(QStringLiteral("tracks"), s->tracks);
    m.insert(QStringLiteral("hasFacilities"), s->hasFacilities);
    m.insert(QStringLiteral("hasTravelAssistance"), s->hasTravelAssistance);
    m.insert(QStringLiteral("hasDepartureTimes"), s->hasDepartureTimes);
    m.insert(QStringLiteral("favourite"), isFavourite(s->code));
    m.insert(QStringLiteral("websiteUrl"), QStringLiteral("https://www.ns.nl/stationsinformatie/") + s->code.toLower());
    const QString lat = QString::number(s->lat, 'f', 6);
    const QString lng = QString::number(s->lng, 'f', 6);
    m.insert(QStringLiteral("mapUrl"), QStringLiteral("https://www.openstreetmap.org/?mlat=%1&mlon=%2#map=17/%1/%2").arg(lat, lng));
    return m;
}

void Planner::loadFacilities(const QString &code)
{
    if (code != m_facilities->stationCode())
        m_facilities->clear();
    if (code.isEmpty())
        return;
    if (!hasApiKey()) {
        m_facilities->setState(code, false, tr("Set your NS API key in Settings."));
        return;
    }
    m_facilities->setState(code, true, QString());
    m_client->fetchFacilities(code);
}

bool Planner::isFavourite(const QString &code) const
{
    return m_favourites.contains(code);
}

void Planner::setFavourite(const QString &code, bool on)
{
    if (code.isEmpty() || on == isFavourite(code))
        return;
    if (on)
        m_favourites << code;
    else
        m_favourites.removeAll(code);
    QSettings().setValue(QStringLiteral("favourites"), m_favourites);
    m_stations->setFavourites(m_favourites);
    syncFavouriteBoard();
    emit favouritesChanged();
    if (on && hasApiKey()) {
        m_board->setLoading(code, true);
        m_boardClient->fetchDepartures(code);
    }
}

void Planner::toggleFavourite(const QString &code)
{
    setFavourite(code, !isFavourite(code));
}

void Planner::refreshFavourites()
{
    if (!hasApiKey())
        return;
    for (const QString &code : m_favourites) {
        m_board->setLoading(code, true);
        m_boardClient->fetchDepartures(code);
    }
}

void Planner::syncFavouriteBoard()
{
    QList<QPair<QString, QString> > entries;
    for (const QString &code : m_favourites)
        entries << qMakePair(code, stationName(code));
    m_board->setStations(entries);
}

QString Planner::exportDirectory() const
{
    if (!m_exportDir.isEmpty())
        return m_exportDir;
    const QString downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    return downloads.isEmpty() ? QDir::homePath() + QStringLiteral("/Downloads") : downloads;
}

void Planner::setExportDirectory(const QString &dir)
{
    m_exportDir = dir;
}

QString Planner::exportTripToCalendar(int row)
{
    const QList<Trip> trips = m_trips->trips();
    if (row < 0 || row >= trips.size()) {
        setError(tr("Trip not found"));
        return QString();
    }
    const Trip &trip = trips.at(row);
    const QByteArray ics = IcsWriter::tripToIcs(trip);
    if (ics.isEmpty()) {
        setError(tr("This trip has no valid times"));
        return QString();
    }
    const QString dir = exportDirectory();
    QDir().mkpath(dir);
    const QString path = dir + QLatin1Char('/') + IcsWriter::fileName(trip);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(ics) != ics.size()) {
        setError(tr("Could not save %1: %2").arg(path, file.errorString()));
        return QString();
    }
    return path;
}

bool Planner::loadStationsCache(bool acceptStale)
{
    QFile file(stationsCachePath());
    if (!file.exists())
        return false;
    const QDateTime modified = QFileInfo(file).lastModified();
    if (!acceptStale && modified.daysTo(QDateTime::currentDateTime()) > kStationsCacheDays)
        return false;
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QList<Station> stations = NsParser::parseStations(file.readAll());
    if (stations.isEmpty())
        return false;
    m_stations->setStations(stations);
    syncFavouriteBoard();
    if (!m_stationsLoaded) {
        m_stationsLoaded = true;
        emit stationsLoadedChanged();
    }
    return true;
}

void Planner::loadStations(bool force)
{
    if (!force && (m_stationsLoaded || m_stationsRequested))
        return;
    if (!force && loadStationsCache(false))
        return;
    if (!hasApiKey()) {
        // Without a key, an old cache is better than nothing.
        loadStationsCache(true);
        return;
    }
    m_stationsRequested = true;
    beginRequest();
    m_client->fetchStations();
}

void Planner::onStationsReady(const QList<Station> &stations, const QByteArray &raw)
{
    m_stationsRequested = false;
    m_stations->setStations(stations);
    syncFavouriteBoard();
    const QString path = stationsCachePath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        file.write(raw);
    if (!m_stationsLoaded) {
        m_stationsLoaded = true;
        emit stationsLoadedChanged();
    }
    endRequest();
}

void Planner::searchStations(const QString &text)
{
    m_stations->setFilter(text);
}

void Planner::setFrom(const QString &code, const QString &name)
{
    m_fromCode = code;
    m_fromName = name.isEmpty() ? stationName(code) : name;
    QSettings settings;
    settings.setValue(QStringLiteral("route/fromCode"), m_fromCode);
    settings.setValue(QStringLiteral("route/fromName"), m_fromName);
    emit routeChanged();
}

void Planner::setTo(const QString &code, const QString &name)
{
    m_toCode = code;
    m_toName = name.isEmpty() ? stationName(code) : name;
    QSettings settings;
    settings.setValue(QStringLiteral("route/toCode"), m_toCode);
    settings.setValue(QStringLiteral("route/toName"), m_toName);
    emit routeChanged();
}

void Planner::swapStations()
{
    const QString code = m_fromCode;
    const QString name = m_fromName;
    setFrom(m_toCode, m_toName);
    setTo(code, name);
}

bool Planner::ensureApiKey()
{
    if (hasApiKey())
        return true;
    setError(tr("No NS API key. Add one in Settings."));
    return false;
}

void Planner::planTrip(const QVariant &dateTime, bool searchForArrival)
{
    if (m_fromCode.isEmpty() || m_toCode.isEmpty()) {
        setError(tr("Choose a departure and arrival station."));
        return;
    }
    if (!ensureApiKey())
        return;
    clearError();
    TripQuery query;
    query.fromStation = m_fromCode;
    query.toStation = m_toCode;
    query.dateTime = dateTime.toDateTime();
    query.searchForArrival = searchForArrival;
    m_lastQuery = query;
    m_earlierContext.clear();
    m_laterContext.clear();
    m_trips->clear();
    rememberTrip();
    beginRequest();
    m_client->fetchTrips(query, NsClient::NewSearch);
}

void Planner::refreshTrips()
{
    if (m_lastQuery.fromStation.isEmpty()) {
        if (!m_fromCode.isEmpty() && !m_toCode.isEmpty())
            planTrip();
        return;
    }
    if (!ensureApiKey())
        return;
    clearError();
    beginRequest();
    m_client->fetchTrips(m_lastQuery, NsClient::NewSearch);
}

void Planner::earlierTrips()
{
    if (m_earlierContext.isEmpty() || !ensureApiKey())
        return;
    TripQuery query = m_lastQuery;
    query.context = m_earlierContext;
    beginRequest();
    m_client->fetchTrips(query, NsClient::EarlierPage);
}

void Planner::laterTrips()
{
    if (m_laterContext.isEmpty() || !ensureApiKey())
        return;
    TripQuery query = m_lastQuery;
    query.context = m_laterContext;
    beginRequest();
    m_client->fetchTrips(query, NsClient::LaterPage);
}

void Planner::onTripsReady(const TripsResult &result, NsClient::PageDirection direction)
{
    switch (direction) {
    case NsClient::NewSearch:
        m_trips->setTrips(result.trips);
        m_earlierContext = result.earlierContext;
        m_laterContext = result.laterContext;
        break;
    case NsClient::EarlierPage:
        m_trips->prependTrips(result.trips);
        m_earlierContext = result.earlierContext;
        break;
    case NsClient::LaterPage:
        m_trips->appendTrips(result.trips);
        m_laterContext = result.laterContext;
        break;
    }
    touchUpdated();
    updateCover();
    endRequest();
}

void Planner::loadDepartures(const QString &code, const QString &name)
{
    if (code != m_depCode) {
        m_departures->clear();
        m_depCode = code;
        m_depName = name.isEmpty() ? stationName(code) : name;
        emit departuresStationChanged();
    }
    refreshDepartures();
}

void Planner::refreshDepartures()
{
    if (m_depCode.isEmpty() || !ensureApiKey())
        return;
    clearError();
    beginRequest();
    m_client->fetchDepartures(m_depCode);
}

void Planner::loadDisruptions(const QString &code, const QString &name)
{
    if (code.isEmpty() || !ensureApiKey())
        return;
    if (code != m_disCode) {
        m_disruptions->clear();
        m_disCode = code;
        m_disName = name.isEmpty() ? stationName(code) : name;
        emit disruptionsStationChanged();
    }
    clearError();
    beginRequest();
    m_client->fetchDisruptions(code);
}

void Planner::onRequestFailed(NsClient::RequestType request, const QString &message, int status)
{
    Q_UNUSED(status)
    if (request == NsClient::FacilitiesRequest) {
        // Shown on the station page only; not part of the global busy state.
        m_facilities->setState(m_facilities->stationCode(), false, message);
        return;
    }
    if (request == NsClient::StationsRequest) {
        m_stationsRequested = false;
        loadStationsCache(true);
    }
    setError(message);
    endRequest();
}

void Planner::clearError()
{
    setError(QString());
}

QString Planner::stationName(const QString &code) const
{
    const Station *station = m_stations->findByCode(code);
    return station ? station->name : code;
}

void Planner::beginRequest()
{
    if (m_pending++ == 0)
        emit busyChanged();
}

void Planner::endRequest()
{
    if (m_pending > 0 && --m_pending == 0)
        emit busyChanged();
}

void Planner::setError(const QString &message)
{
    if (message == m_error)
        return;
    m_error = message;
    emit errorStringChanged();
}

void Planner::touchUpdated()
{
    m_lastUpdated = QTime::currentTime().toString(QStringLiteral("HH:mm"));
    emit lastUpdatedChanged();
}

void Planner::rememberTrip()
{
    QVariantMap entry;
    entry.insert(QStringLiteral("fromCode"), m_fromCode);
    entry.insert(QStringLiteral("fromName"), m_fromName);
    entry.insert(QStringLiteral("toCode"), m_toCode);
    entry.insert(QStringLiteral("toName"), m_toName);
    for (int i = m_recent.size() - 1; i >= 0; --i) {
        const QVariantMap existing = m_recent.at(i).toMap();
        if (existing.value(QStringLiteral("fromCode")) == m_fromCode
                && existing.value(QStringLiteral("toCode")) == m_toCode)
            m_recent.removeAt(i);
    }
    m_recent.prepend(entry);
    while (m_recent.size() > kMaxRecentTrips)
        m_recent.removeLast();
    QSettings settings;
    settings.setValue(QStringLiteral("recentTrips"), m_recent);
    emit recentTripsChanged();
}

void Planner::updateCover()
{
    const QList<Trip> trips = m_trips->trips();
    m_coverTitle = m_fromName + QStringLiteral(" → ") + m_toName;
    m_coverText.clear();
    const QDateTime now = QDateTime::currentDateTime();
    for (int i = 0; i < trips.size(); ++i) {
        const Trip &t = trips.at(i);
        if (t.legs.isEmpty() || t.isCancelled())
            continue;
        const Leg &first = t.legs.first();
        const QDateTime departs = first.originActual.isValid() ? first.originActual : first.originPlanned;
        if (departs < now && i + 1 < trips.size())
            continue;
        m_coverText = formatTime(first.originPlanned);
        const int delay = first.departureDelayMinutes();
        if (delay > 0)
            m_coverText += QStringLiteral(" +%1").arg(delay);
        m_coverText += QStringLiteral(" → ") + formatTime(t.legs.last().destinationPlanned);
        const QString track = first.originActualTrack.isEmpty() ? first.originPlannedTrack : first.originActualTrack;
        if (!track.isEmpty())
            m_coverText += QLatin1Char('\n') + tr("Track %1").arg(track);
        break;
    }
    emit coverChanged();
}
