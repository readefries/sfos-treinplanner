#include "fakeserver.h"
#include "icswriter.h"
#include "nsclient.h"
#include "nsmodels.h"
#include "nsparser.h"
#include "planner.h"

#include <QCoreApplication>
#include <QFile>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrlQuery>
#include <QtTest>

namespace {
QByteArray sample(const char *name)
{
    QFile file(QStringLiteral(SAMPLE_DATA_DIR "/") + QLatin1String(name));
    if (!file.open(QIODevice::ReadOnly))
        qFatal("missing sample %s", name);
    return file.readAll();
}
}

class TestReisplanner : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase();
    void init();

    void parseDateTime_data();
    void parseDateTime();
    void formatDateTime();
    void parseDepartures();
    void parseTrips();
    void parseDisruptions();
    void parseInvalidJson();
    void stationFilter();
    void stationDetails();
    void stationSearchCommonNames_data();
    void stationSearchCommonNames();
    void stationFavouritesFirst();
    void parsePlaces();
    void tripModelDeduplicatesPages();
    void icsForTrip();
    void icsEscapesAndFolds();

    void clientSendsKeyAndParsesDepartures();
    void clientReportsUnauthorized();
    void clientTimesOut();
    void clientEncodesTripQuery();

    void plannerPlansTripAndPages();
    void plannerRequiresApiKey();
    void plannerExportsTripToCalendar();
    void plannerLoadsFacilities();
    void plannerFavouritesBoard();
};

void TestReisplanner::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("harbour-reisplanner-tests"));
    QCoreApplication::setApplicationName(QStringLiteral("harbour-reisplanner-tests"));
}

void TestReisplanner::init()
{
    QSettings().clear();
    qunsetenv("NSAPI_KEY");
    qunsetenv("NSAPI_BASE_URL");
}

void TestReisplanner::parseDateTime_data()
{
    QTest::addColumn<QString>("input");
    QTest::addColumn<bool>("valid");
    QTest::addColumn<int>("offset");
    QTest::addColumn<QString>("utc");
    QTest::newRow("compact offset") << "2026-11-30T21:49:00+0100" << true << 3600 << "2026-11-30T20:49:00";
    QTest::newRow("colon offset") << "2026-07-01T08:00:00+02:00" << true << 7200 << "2026-07-01T06:00:00";
    QTest::newRow("utc") << "2026-07-01T08:00:00Z" << true << 0 << "2026-07-01T08:00:00";
    QTest::newRow("fraction") << "2026-07-01T08:00:00.123+0200" << true << 7200 << "2026-07-01T06:00:00";
    QTest::newRow("garbage") << "tomorrow" << false << 0 << "";
    QTest::newRow("bad offset") << "2026-07-01T08:00:00+2" << false << 0 << "";
}

void TestReisplanner::parseDateTime()
{
    QFETCH(QString, input);
    QFETCH(bool, valid);
    QFETCH(int, offset);
    QFETCH(QString, utc);
    const QDateTime dt = NsParser::parseDateTime(input);
    QCOMPARE(dt.isValid(), valid);
    if (valid) {
        QCOMPARE(dt.offsetFromUtc(), offset);
        QCOMPARE(dt.toUTC().toString(QStringLiteral("yyyy-MM-dd'T'HH:mm:ss")), utc);
    }
}

void TestReisplanner::formatDateTime()
{
    const QDateTime dt(QDate(2026, 12, 8), QTime(18, 5), Qt::OffsetFromUTC, 3600);
    QCOMPARE(NsParser::formatDateTime(dt), QStringLiteral("2026-12-08T18:05:00+01:00"));
    const QDateTime west(QDate(2026, 12, 8), QTime(9, 0), Qt::OffsetFromUTC, -5 * 3600 - 1800);
    QCOMPARE(NsParser::formatDateTime(west), QStringLiteral("2026-12-08T09:00:00-05:30"));
}

void TestReisplanner::parseDepartures()
{
    QString error;
    const QList<Departure> departures = NsParser::parseDepartures(sample("departures.json"), &error);
    QVERIFY(error.isEmpty());
    QCOMPARE(departures.size(), 15);

    const Departure &first = departures.first();
    QCOMPARE(first.direction, QStringLiteral("Breukelen"));
    QCOMPARE(first.trainName, QStringLiteral("NS 7374"));
    QCOMPARE(first.lineNumber, QStringLiteral("S43"));
    QCOMPARE(first.category, QStringLiteral("SPR"));
    QCOMPARE(first.track(), QStringLiteral("14"));
    QCOMPARE(first.delayMinutes(), 0);
    QVERIFY(!first.cancelled);
    QCOMPARE(first.routeStations, QStringList() << QStringLiteral("Zuilen") << QStringLiteral("Maarssen"));

    // Venlo leaves at 22:03:47 instead of 21:54: rounded to +10.
    const Departure &venlo = departures.at(6);
    QCOMPARE(venlo.direction, QStringLiteral("Venlo"));
    QCOMPARE(venlo.lineNumber, QStringLiteral("IC32"));
    QCOMPARE(venlo.delayMinutes(), 10);
    QCOMPARE(departures.at(1).messages.size(), 1);
}

void TestReisplanner::parseTrips()
{
    QString error;
    const TripsResult result = NsParser::parseTrips(sample("trips.json"), &error);
    QVERIFY(error.isEmpty());
    QCOMPARE(result.trips.size(), 5);
    QVERIFY(!result.earlierContext.isEmpty());
    QVERIFY(!result.laterContext.isEmpty());

    const Trip &trip = result.trips.first();
    QCOMPARE(trip.transfers, 1);
    QCOMPARE(trip.status, QStringLiteral("NORMAL"));
    QCOMPARE(trip.priceInCents, 3330);
    QVERIFY(trip.shareUrl.startsWith(QStringLiteral("https://www.ns.nl/")));
    QCOMPARE(trip.legs.size(), 2);

    const Leg &first = trip.legs.at(0);
    QCOMPARE(first.originName, QStringLiteral("Delft"));
    QCOMPARE(first.destinationCode, QStringLiteral("GVC"));
    QCOMPARE(first.lineNumber, QStringLiteral("IC17"));
    QCOMPARE(first.category, QStringLiteral("IC"));
    QCOMPARE(first.originPlannedTrack, QStringLiteral("1"));
    QVERIFY(first.transferMessage.isEmpty());

    const Leg &second = trip.legs.at(1);
    QCOMPARE(second.destinationName, QStringLiteral("Enschede"));
    QCOMPARE(second.lineNumber, QStringLiteral("IC31"));
    QCOMPARE(second.transferMessage, QStringLiteral("14 min. overstaptijd"));
    QCOMPARE(second.intermediateStops, 7);

    QCOMPARE(result.trips.at(1).transfers, 2);
    QCOMPARE(result.trips.at(1).legs.size(), 3);
}

void TestReisplanner::parseDisruptions()
{
    QString error;
    const QList<Disruption> disruptions = NsParser::parseDisruptions(sample("disruptions-ut.json"), &error);
    QVERIFY(error.isEmpty());
    QCOMPARE(disruptions.size(), 3);
    const Disruption &d = disruptions.first();
    QCOMPARE(d.type, QStringLiteral("MAINTENANCE"));
    QCOMPARE(d.title, QStringLiteral("Utrecht - Leiden."));
    QVERIFY(d.active);
    QVERIFY(d.situation.contains(QStringLiteral("Bodegraven")));
    QCOMPARE(d.alternativeTransport, QStringLiteral("er rijden stopbussen"));
    QVERIFY(d.advice.contains(QStringLiteral("Amsterdam Zuid")));
    QCOMPARE(d.impact, 5);
}

void TestReisplanner::parseInvalidJson()
{
    QString error;
    QVERIFY(NsParser::parseTrips("not json", &error).trips.isEmpty());
    QVERIFY(!error.isEmpty());
    error.clear();
    QVERIFY(NsParser::parseDepartures("{\"payload\":{}}", &error).isEmpty());
    QVERIFY(!error.isEmpty());
}

void TestReisplanner::stationFilter()
{
    StationModel model;
    model.setStations(NsParser::parseStations(sample("stations.json")));
    QCOMPARE(model.allStations().size(), 785);

    model.setFilter(QStringLiteral("utrecht c"));
    QVERIFY(model.rowCount() > 0);
    QCOMPARE(model.data(model.index(0), StationModel::CodeRole).toString(), QStringLiteral("UT"));

    model.setFilter(QStringLiteral("asd"));
    QCOMPARE(model.data(model.index(0), StationModel::NameRole).toString(), QStringLiteral("Amsterdam Centraal"));

    model.setFilter(QStringLiteral("hertogenbosch"));
    QVERIFY(model.rowCount() > 0);
    QCOMPARE(model.data(model.index(0), StationModel::CodeRole).toString(), QStringLiteral("HT"));

    model.setFilter(QString());
    QCOMPARE(model.rowCount(), 397);

    QCOMPARE(model.findByCode(QStringLiteral("ut"))->name, QStringLiteral("Utrecht Centraal"));
}

void TestReisplanner::stationDetails()
{
    const QList<Station> stations = NsParser::parseStations(sample("stations.json"));
    Station ht;
    for (const Station &s : stations) {
        if (s.code == QLatin1String("HT"))
            ht = s;
    }
    QCOMPARE(ht.stationType, QStringLiteral("KNOOPPUNT_INTERCITY_STATION"));
    QVERIFY(ht.tracks.contains(QStringLiteral("3a")));
    QCOMPARE(ht.tracks.first(), QStringLiteral("1"));
    QVERIFY(ht.hasFacilities);
    QVERIFY(ht.hasTravelAssistance);
    QVERIFY(ht.hasDepartureTimes);
    QCOMPARE(stationTypeText(ht.stationType), QStringLiteral("Intercity hub"));
}

void TestReisplanner::stationSearchCommonNames_data()
{
    QTest::addColumn<QString>("query");
    QTest::addColumn<QString>("code");
    QTest::addColumn<QString>("matched");
    QTest::newRow("synonym") << "den bosch" << "HT" << "Den Bosch";
    QTest::newRow("no spaces") << "denbosch" << "HT" << "Den Bosch";
    QTest::newRow("no apostrophe") << "shertogenbosch" << "HT" << "";
    QTest::newRow("official") << "'s-Hertogenbosch" << "HT" << "";
    QTest::newRow("nickname") << "mokum" << "ASD" << "Mokum";
    QTest::newRow("nickname apostrophe") << "A'dam" << "ASD" << "A'dam";
    QTest::newRow("nickname plain") << "adam" << "ASD" << "A'dam";
    QTest::newRow("matches official") << "utrecht c" << "UT" << "";
    QTest::newRow("frisian") << "ljouwert" << "LW" << "Ljouwert";
    QTest::newRow("centraal suffix") << "Zwolle CS" << "ZL" << "";
    QTest::newRow("the hague") << "'s-gravenhage" << "GVC" << "'s-Gravenhage";
    QTest::newRow("dordt") << "Dordt" << "DDR" << "Dordt";
}

void TestReisplanner::stationSearchCommonNames()
{
    QFETCH(QString, query);
    QFETCH(QString, code);
    QFETCH(QString, matched);
    StationModel model;
    model.setStations(NsParser::parseStations(sample("stations.json")));
    model.setFilter(query);
    QVERIFY(model.rowCount() > 0);
    QCOMPARE(model.data(model.index(0), StationModel::CodeRole).toString(), code);
    QCOMPARE(model.data(model.index(0), StationModel::MatchedNameRole).toString(), matched);
}

void TestReisplanner::stationFavouritesFirst()
{
    StationModel model;
    model.setStations(NsParser::parseStations(sample("stations.json")));
    model.setFavourites(QStringList() << QStringLiteral("UT") << QStringLiteral("HT"));
    QCOMPARE(model.rowCount(), 397);
    QCOMPARE(model.data(model.index(0), StationModel::CodeRole).toString(), QStringLiteral("UT"));
    QCOMPARE(model.data(model.index(1), StationModel::CodeRole).toString(), QStringLiteral("HT"));
    QVERIFY(model.data(model.index(1), StationModel::FavouriteRole).toBool());
    QVERIFY(!model.data(model.index(2), StationModel::FavouriteRole).toBool());

    // Among equally good matches, a favourite wins.
    model.setFilter(QStringLiteral("utrecht"));
    QCOMPARE(model.data(model.index(0), StationModel::CodeRole).toString(), QStringLiteral("UT"));
}

void TestReisplanner::parsePlaces()
{
    QString error;
    const QList<Facility> facilities = NsParser::parsePlaces(sample("places-ht.json"), &error);
    QVERIFY(error.isEmpty());
    QCOMPARE(facilities.size(), 35);

    QHash<QString, Facility> byName;
    for (const Facility &f : facilities)
        byName.insert(f.name, f);
    QVERIFY(!byName.contains(QStringLiteral("Stations")));
    QVERIFY(!byName.contains(QStringLiteral("Address")));
    QCOMPARE(byName.value(QStringLiteral("OV-fiets")).rentalBikes, 146);
    QCOMPARE(byName.value(QStringLiteral("Starbucks")).category, QStringLiteral("Eten & Drinken"));
    QCOMPARE(byName.value(QStringLiteral("Starbucks")).description, QStringLiteral("Stationshal"));
    QCOMPARE(byName.value(QStringLiteral("Starbucks")).hoursOn(1), QStringLiteral("06:30–19:00"));
    QCOMPARE(byName.value(QStringLiteral("Starbucks")).rentalBikes, -1);
    QCOMPARE(byName.value(QStringLiteral("Kiosk")).locations, 3);
    QVERIFY(byName.contains(QStringLiteral("Taxi")));

    FacilityModel model;
    model.setToday(1);
    model.setFacilities(facilities);
    QCOMPARE(model.rowCount(), 35);
    QCOMPARE(model.data(model.index(0), FacilityModel::CategoryRole).toString(), QStringLiteral("Services"));
    QVERIFY(model.data(model.index(0), FacilityModel::FirstInCategoryRole).toBool());
    QVERIFY(!model.data(model.index(1), FacilityModel::FirstInCategoryRole).toBool());
    int firstFood = -1;
    for (int i = 0; i < model.rowCount() && firstFood < 0; ++i) {
        if (model.data(model.index(i), FacilityModel::CategoryRole).toString() == QLatin1String("Eten & Drinken"))
            firstFood = i;
    }
    QVERIFY(firstFood > 0);
    QVERIFY(model.data(model.index(firstFood), FacilityModel::FirstInCategoryRole).toBool());

    QVERIFY(NsParser::parsePlaces("{\"payload\":{}}", &error).isEmpty());
    QVERIFY(!error.isEmpty());
}

void TestReisplanner::tripModelDeduplicatesPages()
{
    const TripsResult result = NsParser::parseTrips(sample("trips.json"));
    TripModel model;
    model.setTrips(result.trips.mid(1, 2));
    model.prependTrips(result.trips.mid(0, 2));
    model.appendTrips(result.trips.mid(2));
    QCOMPARE(model.rowCount(), 5);
    QCOMPARE(model.data(model.index(0), TripModel::DepartureTimeRole).toString(),
             formatTime(result.trips.first().legs.first().originPlanned));
    QCOMPARE(model.data(model.index(0), TripModel::ProductsRole).toString(), QStringLiteral("IC17 › IC31"));
    QCOMPARE(model.get(0).value(QStringLiteral("legs")).toList().first().toMap().value(QStringLiteral("lineNumber")).toString(),
             QStringLiteral("IC17"));
    QCOMPARE(model.get(0).value(QStringLiteral("legs")).toList().size(), 2);
}

void TestReisplanner::icsForTrip()
{
    const TripsResult result = NsParser::parseTrips(sample("trips.json"));
    const Trip &trip = result.trips.first();
    const QDateTime stamp(QDate(2026, 12, 8), QTime(12, 0), Qt::UTC);
    const QByteArray ics = IcsWriter::tripToIcs(trip, stamp);

    QVERIFY(ics.startsWith("BEGIN:VCALENDAR\r\nVERSION:2.0\r\n"));
    QVERIFY(ics.endsWith("END:VEVENT\r\nEND:VCALENDAR\r\n"));
    // Unfold (RFC 5545 3.1) before checking content.
    const QString text = QString::fromUtf8(QByteArray(ics).replace("\r\n ", ""));
    const QDateTime start = trip.legs.first().originActual.isValid()
            ? trip.legs.first().originActual : trip.legs.first().originPlanned;
    QVERIFY(text.contains(QStringLiteral("DTSTART:")
                          + start.toUTC().toString(QStringLiteral("yyyyMMdd'T'HHmmss'Z'"))));
    QVERIFY(text.contains(QStringLiteral("DTSTAMP:20261208T120000Z")));
    QVERIFY(text.contains(QStringLiteral("SUMMARY:Trein Delft → Enschede\r\n")));
    QVERIFY(text.contains(QStringLiteral("LOCATION:Delft (spoor 1)\r\n")));
    QVERIFY(text.contains(QStringLiteral("14 min. overstaptijd")));
    QVERIFY(text.contains(QStringLiteral("TRIGGER:-PT15M")));
    QVERIFY(text.contains(QStringLiteral("@harbour-reisplanner\r\n")));
    // Same trip gives the same UID, so re-importing updates instead of duplicating.
    QCOMPARE(IcsWriter::tripToIcs(trip, stamp), ics);

    for (const QByteArray &line : ics.split('\n'))
        QVERIFY2(line.size() <= 76, line.constData());
    QVERIFY(IcsWriter::fileName(trip).startsWith(QStringLiteral("reis-DT-ES-")));
    QVERIFY(IcsWriter::tripToIcs(Trip()).isEmpty());
}

void TestReisplanner::icsEscapesAndFolds()
{
    QCOMPARE(IcsWriter::escapeText(QStringLiteral("a,b;c\\d\ne")),
             QStringLiteral("a\\,b\\;c\\\\d\\ne"));

    Trip trip;
    Leg leg;
    leg.originName = QStringLiteral("’s-Hertogenbosch");
    leg.destinationName = QString(80, QChar(0x00EB)); // 2-byte UTF-8 chars
    leg.originPlanned = QDateTime(QDate(2026, 12, 9), QTime(8, 0), Qt::UTC);
    leg.destinationPlanned = leg.originPlanned.addSecs(3600);
    trip.legs << leg;
    const QByteArray ics = IcsWriter::tripToIcs(trip);
    for (const QByteArray &line : ics.split('\n')) {
        QVERIFY(line.size() <= 76);
        // A fold never splits a multi-byte UTF-8 sequence.
        QVERIFY(line.isEmpty() || (static_cast<unsigned char>(line.at(line.startsWith(' ') ? 1 : 0)) & 0xC0) != 0x80);
    }
    QVERIFY(QString::fromUtf8(QByteArray(ics).replace("\r\n ", "")).contains(leg.destinationName));
}

void TestReisplanner::clientSendsKeyAndParsesDepartures()
{
    FakeServer server;
    server.routeFile(QStringLiteral("/api/v2/departures"), QStringLiteral("departures.json"));
    NsClient client;
    client.setBaseUrl(server.baseUrl());
    client.setApiKey(QStringLiteral("secret-test-key"));

    QSignalSpy ready(&client, &NsClient::departuresReady);
    client.fetchDepartures(QStringLiteral("UT"));
    QVERIFY(ready.wait(5000));
    QCOMPARE(ready.first().at(0).toString(), QStringLiteral("UT"));
    QCOMPARE(ready.first().at(1).value<QList<Departure> >().size(), 15);
    QCOMPARE(server.apiKeys().first(), QByteArray("secret-test-key"));
    QCOMPARE(QUrlQuery(server.requests().first()).queryItemValue(QStringLiteral("station")), QStringLiteral("UT"));
}

void TestReisplanner::clientReportsUnauthorized()
{
    FakeServer server;
    FakeServer::Response unauthorized;
    unauthorized.status = 401;
    unauthorized.body = "{\"statusCode\":401,\"message\":\"Access denied due to invalid subscription key.\"}";
    server.route(QStringLiteral("/api/v3/trips"), unauthorized);
    NsClient client;
    client.setBaseUrl(server.baseUrl());

    QSignalSpy failed(&client, &NsClient::requestFailed);
    QSignalSpy ready(&client, &NsClient::tripsReady);
    TripQuery query;
    query.fromStation = QStringLiteral("UT");
    query.toStation = QStringLiteral("ASD");
    client.fetchTrips(query);
    QVERIFY(failed.wait(5000));
    QCOMPARE(failed.first().at(0).value<NsClient::RequestType>(), NsClient::TripsRequest);
    QVERIFY(failed.first().at(1).toString().contains(QStringLiteral("API key")));
    QCOMPARE(failed.first().at(2).toInt(), 401);
    QCOMPARE(ready.count(), 0);
}

void TestReisplanner::clientTimesOut()
{
    FakeServer server;
    FakeServer::Response hang;
    hang.hang = true;
    server.route(QStringLiteral("/api/v2/stations"), hang);
    NsClient client;
    client.setBaseUrl(server.baseUrl());
    client.setTimeout(200);

    QSignalSpy failed(&client, &NsClient::requestFailed);
    client.fetchStations();
    QVERIFY(failed.wait(5000));
    QCOMPARE(failed.first().at(0).value<NsClient::RequestType>(), NsClient::StationsRequest);
    QCOMPARE(failed.first().at(2).toInt(), 0);
    QVERIFY(failed.first().at(1).toString().contains(QStringLiteral("in time")));
}

void TestReisplanner::clientEncodesTripQuery()
{
    FakeServer server;
    server.routeFile(QStringLiteral("/api/v3/trips"), QStringLiteral("trips.json"));
    NsClient client;
    client.setBaseUrl(server.baseUrl());

    TripQuery query;
    query.fromStation = QStringLiteral("DT");
    query.toStation = QStringLiteral("ES");
    query.dateTime = QDateTime(QDate(2026, 12, 8), QTime(18, 30), Qt::OffsetFromUTC, 3600);
    query.searchForArrival = true;
    query.context = QStringLiteral("harp|OF|a+b µ");

    QSignalSpy ready(&client, &NsClient::tripsReady);
    client.fetchTrips(query, NsClient::LaterPage);
    QVERIFY(ready.wait(5000));
    QCOMPARE(ready.first().at(1).value<NsClient::PageDirection>(), NsClient::LaterPage);

    const QUrlQuery sent(server.requests().first());
    QCOMPARE(sent.queryItemValue(QStringLiteral("fromStation")), QStringLiteral("DT"));
    QCOMPARE(sent.queryItemValue(QStringLiteral("toStation")), QStringLiteral("ES"));
    QCOMPARE(sent.queryItemValue(QStringLiteral("searchForArrival")), QStringLiteral("true"));
    QCOMPARE(sent.queryItemValue(QStringLiteral("dateTime"), QUrl::FullyDecoded),
             QStringLiteral("2026-12-08T18:30:00+01:00"));
    QCOMPARE(sent.queryItemValue(QStringLiteral("context"), QUrl::FullyDecoded),
             QStringLiteral("harp|OF|a+b µ"));
}

void TestReisplanner::plannerPlansTripAndPages()
{
    FakeServer server;
    server.routeFile(QStringLiteral("/api/v3/trips"), QStringLiteral("trips.json"));
    server.routeFile(QStringLiteral("/api/v2/stations"), QStringLiteral("stations.json"));
    qputenv("NSAPI_KEY", "env-key");
    qputenv("NSAPI_BASE_URL", server.baseUrl().toString().toUtf8());
    QFile::remove(Planner().stationsCachePath());

    Planner planner;
    QVERIFY(planner.hasApiKey());
    QVERIFY(planner.apiKeyFromEnvironment());

    QSignalSpy stationsLoaded(&planner, &Planner::stationsLoadedChanged);
    planner.loadStations();
    QVERIFY(stationsLoaded.wait(5000));
    QVERIFY(QFile::exists(planner.stationsCachePath()));
    QCOMPARE(planner.stationName(QStringLiteral("DT")), QStringLiteral("Delft"));

    planner.setFrom(QStringLiteral("DT"), QString());
    planner.setTo(QStringLiteral("ES"), QStringLiteral("Enschede"));
    QCOMPARE(planner.fromName(), QStringLiteral("Delft"));

    QSignalSpy busy(&planner, &Planner::busyChanged);
    planner.planTrip();
    QVERIFY(planner.busy());
    QTRY_VERIFY_WITH_TIMEOUT(!planner.busy(), 5000);
    QVERIFY(planner.errorString().isEmpty());
    QCOMPARE(planner.trips()->rowCount(), 5);
    QCOMPARE(planner.coverTitle(), QStringLiteral("Delft → Enschede"));
    QCOMPARE(planner.recentTrips().size(), 1);
    QCOMPARE(planner.recentTrips().first().toMap().value(QStringLiteral("toCode")).toString(), QStringLiteral("ES"));

    // The fake returns the same page again: nothing new is appended.
    planner.laterTrips();
    QTRY_VERIFY_WITH_TIMEOUT(!planner.busy(), 5000);
    QCOMPARE(planner.trips()->rowCount(), 5);
    QVERIFY(!QUrlQuery(server.requests().last()).queryItemValue(QStringLiteral("context")).isEmpty());

    planner.swapStations();
    QCOMPARE(planner.fromCode(), QStringLiteral("ES"));
    QCOMPARE(planner.toName(), QStringLiteral("Delft"));
}

void TestReisplanner::plannerRequiresApiKey()
{
    // Nothing listens here: any request fails fast instead of reaching the real API.
    qputenv("NSAPI_BASE_URL", "http://127.0.0.1:9/reisinformatie-api");
    Planner planner;
    QVERIFY(!planner.hasApiKey());
    planner.setFrom(QStringLiteral("UT"), QStringLiteral("Utrecht Centraal"));
    planner.setTo(QStringLiteral("ASD"), QStringLiteral("Amsterdam Centraal"));
    planner.planTrip();
    QVERIFY(!planner.busy());
    QVERIFY(planner.errorString().contains(QStringLiteral("API key")));

    planner.setApiKey(QStringLiteral(" stored-key "));
    QCOMPARE(planner.apiKey(), QStringLiteral("stored-key"));
    QVERIFY(planner.errorString().isEmpty());
    QCOMPARE(QSettings().value(QStringLiteral("apiKey")).toString(), QStringLiteral("stored-key"));
}

void TestReisplanner::plannerExportsTripToCalendar()
{
    FakeServer server;
    server.routeFile(QStringLiteral("/api/v3/trips"), QStringLiteral("trips.json"));
    qputenv("NSAPI_KEY", "env-key");
    qputenv("NSAPI_BASE_URL", server.baseUrl().toString().toUtf8());

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Planner planner;
    planner.setExportDirectory(dir.path() + QStringLiteral("/Downloads"));

    QVERIFY(planner.exportTripToCalendar(0).isEmpty());
    QVERIFY(!planner.errorString().isEmpty());
    planner.clearError();

    planner.setFrom(QStringLiteral("DT"), QStringLiteral("Delft"));
    planner.setTo(QStringLiteral("ES"), QStringLiteral("Enschede"));
    planner.planTrip();
    QTRY_VERIFY_WITH_TIMEOUT(!planner.busy(), 5000);
    QCOMPARE(planner.trips()->rowCount(), 5);

    const QString path = planner.exportTripToCalendar(1);
    QVERIFY2(!path.isEmpty(), qPrintable(planner.errorString()));
    QVERIFY(path.startsWith(dir.path() + QStringLiteral("/Downloads/reis-DT-ES-")));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray content = file.readAll();
    QVERIFY(content.startsWith("BEGIN:VCALENDAR"));
    QVERIFY(content.contains("SUMMARY:Trein Delft"));
}

void TestReisplanner::plannerLoadsFacilities()
{
    FakeServer server;
    server.routeFile(QStringLiteral("/places-api/v2/places"), QStringLiteral("places-ht.json"));
    qputenv("NSAPI_KEY", "env-key");
    qputenv("NSAPI_BASE_URL", server.baseUrl().toString().toUtf8());

    Planner planner;
    planner.loadFacilities(QStringLiteral("HT"));
    QVERIFY(planner.facilities()->loading());
    QVERIFY(!planner.busy());
    QTRY_VERIFY_WITH_TIMEOUT(!planner.facilities()->loading(), 5000);
    QVERIFY2(planner.facilities()->error().isEmpty(), qPrintable(planner.facilities()->error()));
    QCOMPARE(planner.facilities()->rowCount(), 35);
    const QUrlQuery query(server.requests().last());
    QCOMPARE(query.queryItemValue(QStringLiteral("station_code")), QStringLiteral("HT"));

    // Failures stay on the station page instead of the global error.
    server.routeFile(QStringLiteral("/places-api/v2/places"), QStringLiteral("places-ht.json"), 500);
    planner.loadFacilities(QStringLiteral("UT"));
    QCOMPARE(planner.facilities()->rowCount(), 0);
    QTRY_VERIFY_WITH_TIMEOUT(!planner.facilities()->loading(), 5000);
    QVERIFY(!planner.facilities()->error().isEmpty());
    QVERIFY(planner.errorString().isEmpty());

    NsClient client;
    client.setBaseUrl(QUrl(QStringLiteral("https://gateway.apiportal.ns.nl/reisinformatie-api/")));
    QCOMPARE(client.placesBaseUrl().toString(), QStringLiteral("https://gateway.apiportal.ns.nl/places-api"));
}

void TestReisplanner::plannerFavouritesBoard()
{
    FakeServer server;
    server.routeFile(QStringLiteral("/api/v2/departures"), QStringLiteral("departures.json"));
    qputenv("NSAPI_KEY", "env-key");
    qputenv("NSAPI_BASE_URL", server.baseUrl().toString().toUtf8());
    QFile::remove(Planner().stationsCachePath());

    {
        Planner planner;
        QSignalSpy changed(&planner, &Planner::favouritesChanged);
        planner.setFavourite(QStringLiteral("UT"), true);
        planner.toggleFavourite(QStringLiteral("HT"));
        planner.setFavourite(QStringLiteral("UT"), true);
        QCOMPARE(changed.count(), 2);
        QCOMPARE(planner.favourites(), QStringList() << QStringLiteral("UT") << QStringLiteral("HT"));
        QVERIFY(planner.isFavourite(QStringLiteral("HT")));

        FavouritesModel *board = planner.favouriteBoard();
        QCOMPARE(board->rowCount(), 2);
        QTRY_VERIFY_WITH_TIMEOUT(!board->loading(), 5000);
        const QVariantList departures = board->data(board->index(0), FavouritesModel::DeparturesRole).toList();
        QCOMPARE(departures.size(), int(FavouritesModel::kDeparturesPerStation));
        QVERIFY(!departures.first().toMap().value(QStringLiteral("direction")).toString().isEmpty());
        QVERIFY(!board->lastUpdated().isEmpty());
        QVERIFY(planner.errorString().isEmpty());
    }

    // Persisted, and a failing station only marks its own row.
    Planner planner;
    QCOMPARE(planner.favourites().size(), 2);
    server.routeFile(QStringLiteral("/api/v2/departures"), QStringLiteral("departures.json"), 500);
    planner.refreshFavourites();
    FavouritesModel *board = planner.favouriteBoard();
    QVERIFY(board->loading());
    QTRY_VERIFY_WITH_TIMEOUT(!board->loading(), 5000);
    QVERIFY(!board->data(board->index(1), FavouritesModel::ErrorRole).toString().isEmpty());
    QVERIFY(planner.errorString().isEmpty());

    planner.toggleFavourite(QStringLiteral("UT"));
    QCOMPARE(board->rowCount(), 1);
    QCOMPARE(board->data(board->index(0), FavouritesModel::CodeRole).toString(), QStringLiteral("HT"));
}

QTEST_GUILESS_MAIN(TestReisplanner)
#include "tst_reisplanner.moc"
