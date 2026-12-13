#ifndef NSPARSER_H
#define NSPARSER_H

#include "nstypes.h"

#include <QByteArray>

// Pure JSON -> struct conversion for the NS Reisinformatie API.
// Every function returns an empty result and sets *error when the payload
// is not the JSON shape that endpoint documents.
namespace NsParser {

QDateTime parseDateTime(const QString &value);
QString formatDateTime(const QDateTime &dateTime);

QList<Station> parseStations(const QByteArray &json, QString *error = 0);
QList<Departure> parseDepartures(const QByteArray &json, QString *error = 0);
TripsResult parseTrips(const QByteArray &json, QString *error = 0);
QList<Disruption> parseDisruptions(const QByteArray &json, QString *error = 0);
// Places API: facilities, shops and services at a station, grouped per kind.
QList<Facility> parsePlaces(const QByteArray &json, QString *error = 0);
QString parseErrorMessage(const QByteArray &json);

}

#endif // NSPARSER_H
