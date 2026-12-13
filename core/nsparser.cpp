#include "nsparser.h"
#include "nstypes.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

int delayInMinutes(const QDateTime &planned, const QDateTime &actual)
{
    if (!planned.isValid() || !actual.isValid())
        return 0;
    const qint64 secs = planned.secsTo(actual);
    // Round to the nearest minute, like the NS app (9m47s late shows +10).
    return secs >= 0 ? int((secs + 30) / 60) : -int((-secs + 30) / 60);
}

int Departure::delayMinutes() const
{
    return delayInMinutes(planned, actual);
}

QString Departure::track() const
{
    return actualTrack.isEmpty() ? plannedTrack : actualTrack;
}

bool Departure::trackChanged() const
{
    return !actualTrack.isEmpty() && !plannedTrack.isEmpty() && actualTrack != plannedTrack;
}

int Leg::departureDelayMinutes() const
{
    return delayInMinutes(originPlanned, originActual);
}

int Leg::arrivalDelayMinutes() const
{
    return delayInMinutes(destinationPlanned, destinationActual);
}

QString Facility::hoursOn(int dayOfWeek) const
{
    for (const OpeningHours &h : openingHours) {
        if (h.dayOfWeek == dayOfWeek && !h.startTime.isEmpty())
            return h.startTime + QStringLiteral("–") + h.endTime;
    }
    return QString();
}

bool Trip::isCancelled() const
{
    return status == QLatin1String("CANCELLED");
}

namespace {

QJsonDocument parseDocument(const QByteArray &json, QString *error)
{
    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError && error)
        *error = QStringLiteral("Invalid JSON: %1").arg(parseError.errorString());
    return doc;
}

void setError(QString *error, const QString &message)
{
    if (error)
        *error = message;
}

QString str(const QJsonObject &o, const char *key)
{
    return o.value(QLatin1String(key)).toString();
}

QStringList stringList(const QJsonArray &array)
{
    QStringList result;
    for (int i = 0; i < array.size(); ++i) {
        const QString s = array.at(i).toString();
        if (!s.isEmpty())
            result << s;
    }
    return result;
}

Station parseStation(const QJsonObject &o)
{
    Station s;
    s.code = str(o, "code");
    s.uicCode = str(o, "UICCode");
    s.country = str(o, "land");
    const QJsonObject names = o.value(QLatin1String("namen")).toObject();
    s.name = str(names, "lang");
    s.mediumName = str(names, "middel");
    s.shortName = str(names, "kort");
    s.synonyms = stringList(o.value(QLatin1String("synoniemen")).toArray());
    s.lat = o.value(QLatin1String("lat")).toDouble();
    s.lng = o.value(QLatin1String("lng")).toDouble();
    s.stationType = str(o, "stationType");
    s.hasFacilities = o.value(QLatin1String("heeftFaciliteiten")).toBool();
    s.hasTravelAssistance = o.value(QLatin1String("heeftReisassistentie")).toBool();
    s.hasDepartureTimes = o.value(QLatin1String("heeftVertrektijden")).toBool(true);
    const QJsonArray tracks = o.value(QLatin1String("sporen")).toArray();
    for (int i = 0; i < tracks.size(); ++i) {
        const QString track = str(tracks.at(i).toObject(), "spoorNummer");
        if (!track.isEmpty())
            s.tracks << track;
    }
    return s;
}

Departure parseDeparture(const QJsonObject &o)
{
    Departure d;
    d.direction = str(o, "direction");
    d.trainName = str(o, "name").simplified();
    d.planned = NsParser::parseDateTime(str(o, "plannedDateTime"));
    d.actual = NsParser::parseDateTime(str(o, "actualDateTime"));
    d.plannedTrack = str(o, "plannedTrack");
    d.actualTrack = str(o, "actualTrack");
    d.cancelled = o.value(QLatin1String("cancelled")).toBool();
    d.status = str(o, "departureStatus");

    const QJsonObject product = o.value(QLatin1String("product")).toObject();
    d.category = str(product, "categoryCode");
    if (d.category.isEmpty())
        d.category = str(o, "trainCategory");
    d.lineNumber = str(product, "lineNumber").simplified();
    d.categoryName = str(product, "longCategoryName");
    d.operatorName = str(product, "operatorName");

    const QJsonArray route = o.value(QLatin1String("routeStations")).toArray();
    for (int i = 0; i < route.size(); ++i)
        d.routeStations << str(route.at(i).toObject(), "mediumName");

    const QJsonArray messages = o.value(QLatin1String("messages")).toArray();
    for (int i = 0; i < messages.size(); ++i) {
        const QString m = str(messages.at(i).toObject(), "message");
        if (!m.isEmpty())
            d.messages << m;
    }
    return d;
}

Leg parseLeg(const QJsonObject &o)
{
    Leg l;
    l.name = str(o, "name");
    l.direction = str(o, "direction");
    l.travelType = str(o, "travelType");
    l.crowdForecast = str(o, "crowdForecast");
    l.cancelled = o.value(QLatin1String("cancelled")).toBool();
    l.partCancelled = o.value(QLatin1String("partCancelled")).toBool();
    l.changePossible = o.value(QLatin1String("changePossible")).toBool(true);

    const QJsonObject product = o.value(QLatin1String("product")).toObject();
    l.category = str(product, "categoryCode");
    l.lineNumber = str(product, "lineNumber").simplified();
    l.categoryName = str(product, "displayName");
    if (l.categoryName.isEmpty())
        l.categoryName = str(product, "longCategoryName");

    const QJsonObject origin = o.value(QLatin1String("origin")).toObject();
    l.originName = str(origin, "name");
    l.originCode = str(origin, "stationCode");
    l.originPlannedTrack = str(origin, "plannedTrack");
    l.originActualTrack = str(origin, "actualTrack");
    l.originPlanned = NsParser::parseDateTime(str(origin, "plannedDateTime"));
    l.originActual = NsParser::parseDateTime(str(origin, "actualDateTime"));

    const QJsonObject destination = o.value(QLatin1String("destination")).toObject();
    l.destinationName = str(destination, "name");
    l.destinationCode = str(destination, "stationCode");
    l.destinationPlannedTrack = str(destination, "plannedTrack");
    l.destinationActualTrack = str(destination, "actualTrack");
    l.destinationPlanned = NsParser::parseDateTime(str(destination, "plannedDateTime"));
    l.destinationActual = NsParser::parseDateTime(str(destination, "actualDateTime"));

    // Stops include origin and destination; passing stops are not real stops.
    const QJsonArray stops = o.value(QLatin1String("stops")).toArray();
    int stopping = 0;
    for (int i = 0; i < stops.size(); ++i) {
        if (!stops.at(i).toObject().value(QLatin1String("passing")).toBool())
            ++stopping;
    }
    l.intermediateStops = qMax(0, stopping - 2);

    const QJsonArray transfer = o.value(QLatin1String("transferMessages")).toArray();
    if (!transfer.isEmpty())
        l.transferMessage = str(transfer.at(0).toObject(), "message");
    return l;
}

Trip parseTrip(const QJsonObject &o)
{
    Trip t;
    t.uid = str(o, "uid");
    t.ctxRecon = str(o, "ctxRecon");
    t.status = str(o, "status");
    t.crowdForecast = str(o, "crowdForecast");
    t.plannedDurationMinutes = o.value(QLatin1String("plannedDurationInMinutes")).toInt();
    t.actualDurationMinutes = o.value(QLatin1String("actualDurationInMinutes")).toInt(t.plannedDurationMinutes);
    t.transfers = o.value(QLatin1String("transfers")).toInt();
    t.optimal = o.value(QLatin1String("optimal")).toBool();
    t.realtime = o.value(QLatin1String("realtime")).toBool();
    if (o.contains(QLatin1String("punctuality")))
        t.punctuality = o.value(QLatin1String("punctuality")).toDouble();
    t.shareUrl = str(o.value(QLatin1String("shareUrl")).toObject(), "uri");

    const QJsonObject fare = o.value(QLatin1String("productFare")).toObject();
    if (fare.contains(QLatin1String("priceInCents")))
        t.priceInCents = fare.value(QLatin1String("priceInCents")).toInt();

    const QJsonArray legs = o.value(QLatin1String("legs")).toArray();
    for (int i = 0; i < legs.size(); ++i)
        t.legs << parseLeg(legs.at(i).toObject());
    return t;
}

Disruption parseDisruption(const QJsonObject &o)
{
    Disruption d;
    d.id = str(o, "id");
    d.type = str(o, "type");
    d.title = str(o, "title");
    d.period = str(o, "period");
    d.active = o.value(QLatin1String("isActive")).toBool();
    d.start = NsParser::parseDateTime(str(o, "start"));
    d.end = NsParser::parseDateTime(str(o, "end"));
    d.impact = o.value(QLatin1String("impact")).toObject().value(QLatin1String("value")).toInt();

    const QJsonArray timespans = o.value(QLatin1String("timespans")).toArray();
    if (!timespans.isEmpty()) {
        const QJsonObject span = timespans.at(0).toObject();
        if (d.period.isEmpty())
            d.period = str(span, "period");
        d.situation = str(span.value(QLatin1String("situation")).toObject(), "label");
        d.cause = str(span.value(QLatin1String("cause")).toObject(), "label");
        d.alternativeTransport = str(span.value(QLatin1String("alternativeTransport")).toObject(), "label");
        d.additionalTravelTime = str(span.value(QLatin1String("additionalTravelTime")).toObject(), "label");
        d.advice = stringList(span.value(QLatin1String("advices")).toArray()).join(QLatin1Char('\n'));
    }
    // Calamities have a flat description instead of timespans.
    if (d.situation.isEmpty())
        d.situation = str(o, "description");
    return d;
}

} // namespace

namespace NsParser {

QDateTime parseDateTime(const QString &value)
{
    const QString v = value.trimmed();
    if (v.length() < 19)
        return QDateTime();
    const QDateTime local = QDateTime::fromString(v.left(19), QStringLiteral("yyyy-MM-dd'T'HH:mm:ss"));
    if (!local.isValid())
        return QDateTime();

    QString rest = v.mid(19);
    if (rest.startsWith(QLatin1Char('.'))) {
        int i = 1;
        while (i < rest.length() && rest.at(i).isDigit())
            ++i;
        rest = rest.mid(i);
    }

    int offsetSecs = 0;
    if (rest.isEmpty()) {
        return QDateTime(local.date(), local.time(), Qt::LocalTime);
    } else if (rest != QLatin1String("Z")) {
        const QChar sign = rest.at(0);
        QString digits = rest.mid(1);
        digits.remove(QLatin1Char(':'));
        if ((sign != QLatin1Char('+') && sign != QLatin1Char('-')) || digits.length() != 4)
            return QDateTime();
        bool okH = false, okM = false;
        const int hours = digits.left(2).toInt(&okH);
        const int minutes = digits.mid(2).toInt(&okM);
        if (!okH || !okM)
            return QDateTime();
        offsetSecs = (hours * 3600 + minutes * 60) * (sign == QLatin1Char('-') ? -1 : 1);
    }
    return QDateTime(local.date(), local.time(), Qt::OffsetFromUTC, offsetSecs);
}

QString formatDateTime(const QDateTime &dateTime)
{
    const int offset = dateTime.offsetFromUtc();
    const int absOffset = qAbs(offset);
    return dateTime.toString(QStringLiteral("yyyy-MM-dd'T'HH:mm:ss"))
            + (offset < 0 ? QLatin1Char('-') : QLatin1Char('+'))
            + QStringLiteral("%1:%2").arg(absOffset / 3600, 2, 10, QLatin1Char('0'))
                                      .arg((absOffset % 3600) / 60, 2, 10, QLatin1Char('0'));
}

QList<Station> parseStations(const QByteArray &json, QString *error)
{
    QList<Station> result;
    const QJsonDocument doc = parseDocument(json, error);
    const QJsonValue payload = doc.object().value(QLatin1String("payload"));
    if (!payload.isArray()) {
        if (error && error->isEmpty())
            setError(error, QStringLiteral("Unexpected stations response"));
        return result;
    }
    const QJsonArray array = payload.toArray();
    for (int i = 0; i < array.size(); ++i) {
        const Station s = parseStation(array.at(i).toObject());
        if (!s.code.isEmpty() && !s.name.isEmpty())
            result << s;
    }
    return result;
}

QList<Facility> parsePlaces(const QByteArray &json, QString *error)
{
    QList<Facility> result;
    const QJsonDocument doc = parseDocument(json, error);
    const QJsonValue payload = doc.object().value(QLatin1String("payload"));
    if (!payload.isArray()) {
        if (error && error->isEmpty())
            setError(error, QStringLiteral("Unexpected places response"));
        return result;
    }
    const QJsonArray groups = payload.toArray();
    for (int i = 0; i < groups.size(); ++i) {
        const QJsonObject g = groups.at(i).toObject();
        Facility f;
        f.type = str(g, "type");
        if (f.type != QLatin1String("stationfacility") && f.type != QLatin1String("station-retail")
                && f.type != QLatin1String("station-taxi"))
            continue;
        f.name = str(g, "name");
        if (f.type == QLatin1String("station-taxi"))
            f.name = QStringLiteral("Taxi");
        // First category is the display group (Services, Eten & Drinken, Winkelen).
        f.category = stringList(g.value(QLatin1String("categories")).toArray()).value(0);
        if (f.category.isEmpty())
            f.category = QStringLiteral("Services");
        f.openState = str(g, "open");
        f.openingText = str(g, "nextOpeningTime");

        const QJsonArray locations = g.value(QLatin1String("locations")).toArray();
        f.locations = locations.size();
        if (!locations.isEmpty()) {
            const QJsonObject l = locations.first().toObject();
            if (f.locations == 1)
                f.description = str(l, "description").trimmed();
            if (f.openState.isEmpty())
                f.openState = str(l, "open");
            if (f.openingText.isEmpty())
                f.openingText = str(l, "nextOpeningTime");
            const QJsonArray hours = l.value(QLatin1String("openingHours")).toArray();
            for (int h = 0; h < hours.size(); ++h) {
                const QJsonObject ho = hours.at(h).toObject();
                OpeningHours oh;
                oh.dayOfWeek = ho.value(QLatin1String("dayOfWeek")).toInt();
                oh.startTime = str(ho, "startTime");
                oh.endTime = str(ho, "endTime");
                oh.closesNextDay = ho.value(QLatin1String("closesNextDay")).toBool();
                f.openingHours << oh;
            }
            const QJsonArray sites = l.value(QLatin1String("sites")).toArray();
            if (!sites.isEmpty())
                f.url = str(sites.first().toObject(), "url");
            const QJsonValue bikes = l.value(QLatin1String("extra")).toObject().value(QLatin1String("rentalBikes"));
            if (!bikes.isUndefined() && !bikes.isNull())
                f.rentalBikes = bikes.isString() ? bikes.toString().toInt() : bikes.toInt();
        }
        if (f.openState == QLatin1String("Unknown") && f.openingText.startsWith(QLatin1String("Openingstijden onbekend")))
            f.openingText.clear();
        if (!f.name.isEmpty())
            result << f;
    }
    return result;
}

QList<Departure> parseDepartures(const QByteArray &json, QString *error)
{
    QList<Departure> result;
    const QJsonDocument doc = parseDocument(json, error);
    const QJsonValue departures = doc.object().value(QLatin1String("payload"))
            .toObject().value(QLatin1String("departures"));
    if (!departures.isArray()) {
        if (error && error->isEmpty())
            setError(error, QStringLiteral("Unexpected departures response"));
        return result;
    }
    const QJsonArray array = departures.toArray();
    for (int i = 0; i < array.size(); ++i)
        result << parseDeparture(array.at(i).toObject());
    return result;
}

TripsResult parseTrips(const QByteArray &json, QString *error)
{
    TripsResult result;
    const QJsonDocument doc = parseDocument(json, error);
    const QJsonObject root = doc.object();
    const QJsonValue trips = root.value(QLatin1String("trips"));
    if (!trips.isArray()) {
        if (error && error->isEmpty())
            setError(error, QStringLiteral("Unexpected trips response"));
        return result;
    }
    const QJsonArray array = trips.toArray();
    for (int i = 0; i < array.size(); ++i)
        result.trips << parseTrip(array.at(i).toObject());
    result.earlierContext = str(root, "scrollRequestBackwardContext");
    result.laterContext = str(root, "scrollRequestForwardContext");
    return result;
}

QList<Disruption> parseDisruptions(const QByteArray &json, QString *error)
{
    QList<Disruption> result;
    const QJsonDocument doc = parseDocument(json, error);
    if (!doc.isArray()) {
        if (error && error->isEmpty())
            setError(error, QStringLiteral("Unexpected disruptions response"));
        return result;
    }
    const QJsonArray array = doc.array();
    for (int i = 0; i < array.size(); ++i)
        result << parseDisruption(array.at(i).toObject());
    return result;
}

QString parseErrorMessage(const QByteArray &json)
{
    const QJsonObject o = QJsonDocument::fromJson(json).object();
    QString message = str(o, "message");
    if (message.isEmpty())
        message = str(o.value(QLatin1String("errors")).toArray().at(0).toObject(), "message");
    return message;
}

} // namespace NsParser
