#ifndef ICSWRITER_H
#define ICSWRITER_H

#include "nstypes.h"

#include <QByteArray>
#include <QDateTime>

// Serialises a trip as an iCalendar (RFC 5545) VEVENT that the Sailfish
// calendar can import.
namespace IcsWriter {

QByteArray tripToIcs(const Trip &trip, const QDateTime &stamp = QDateTime::currentDateTimeUtc());
QString fileName(const Trip &trip);
QString escapeText(const QString &text);

}

#endif // ICSWRITER_H
