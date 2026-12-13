#ifndef NSTYPES_H
#define NSTYPES_H

#include <QDateTime>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringList>

struct Station
{
    QString code;
    QString uicCode;
    QString name;
    QString mediumName;
    QString shortName;
    QString country;
    QStringList synonyms;
    QString stationType;
    QStringList tracks;
    double lat = 0.0;
    double lng = 0.0;
    bool hasFacilities = false;
    bool hasTravelAssistance = false;
    bool hasDepartureTimes = true;
};

struct OpeningHours
{
    int dayOfWeek = 0;          // 1 = Monday ... 7 = Sunday
    QString startTime;
    QString endTime;
    bool closesNextDay = false;
};

// A facility, shop or service at a station (NS Places API).
struct Facility
{
    QString name;
    QString type;               // stationfacility, station-retail, station-taxi
    QString category;           // Services, Eten & Drinken, Winkelen, ...
    QString description;
    QString openState;          // Yes, No, Unknown
    QString openingText;
    QString url;
    QList<OpeningHours> openingHours;
    int locations = 0;
    int rentalBikes = -1;

    QString hoursOn(int dayOfWeek) const;
};

struct Departure
{
    QString direction;
    QString trainName;
    QString lineNumber;         // 2027 line code, e.g. "IC36" or "S66"
    QString category;
    QString categoryName;
    QString operatorName;
    QString plannedTrack;
    QString actualTrack;
    QString status;
    QDateTime planned;
    QDateTime actual;
    bool cancelled = false;
    QStringList routeStations;
    QStringList messages;

    int delayMinutes() const;
    QString track() const;
    bool trackChanged() const;
};

struct Leg
{
    QString name;
    QString lineNumber;         // 2027 line code, e.g. "IC36" or "S66"
    QString direction;
    QString category;
    QString categoryName;
    QString travelType;
    QString crowdForecast;
    QString originName;
    QString originCode;
    QString originPlannedTrack;
    QString originActualTrack;
    QDateTime originPlanned;
    QDateTime originActual;
    QString destinationName;
    QString destinationCode;
    QString destinationPlannedTrack;
    QString destinationActualTrack;
    QDateTime destinationPlanned;
    QDateTime destinationActual;
    QString transferMessage;
    int intermediateStops = 0;
    bool cancelled = false;
    bool partCancelled = false;
    bool changePossible = true;

    int departureDelayMinutes() const;
    int arrivalDelayMinutes() const;
};

struct Trip
{
    QString uid;
    QString ctxRecon;
    QString status;
    QString crowdForecast;
    QString shareUrl;
    int plannedDurationMinutes = 0;
    int actualDurationMinutes = 0;
    int transfers = 0;
    int priceInCents = -1;
    double punctuality = -1.0;
    bool optimal = false;
    bool realtime = false;
    QList<Leg> legs;

    bool isCancelled() const;
};

struct TripsResult
{
    QList<Trip> trips;
    QString earlierContext;
    QString laterContext;
};

struct Disruption
{
    QString id;
    QString type;
    QString title;
    QString period;
    QString situation;
    QString cause;
    QString advice;
    QString alternativeTransport;
    QString additionalTravelTime;
    QDateTime start;
    QDateTime end;
    int impact = 0;
    bool active = false;
};

int delayInMinutes(const QDateTime &planned, const QDateTime &actual);

Q_DECLARE_METATYPE(Station)
Q_DECLARE_METATYPE(QList<Station>)
Q_DECLARE_METATYPE(Departure)
Q_DECLARE_METATYPE(QList<Departure>)
Q_DECLARE_METATYPE(Trip)
Q_DECLARE_METATYPE(TripsResult)
Q_DECLARE_METATYPE(Disruption)
Q_DECLARE_METATYPE(QList<Disruption>)
Q_DECLARE_METATYPE(Facility)
Q_DECLARE_METATYPE(QList<Facility>)

#endif // NSTYPES_H
