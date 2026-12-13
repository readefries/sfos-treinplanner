#include "icswriter.h"

#include <QCryptographicHash>
#include <QStringList>

namespace {

QDateTime effective(const QDateTime &planned, const QDateTime &actual)
{
    return actual.isValid() ? actual : planned;
}

QString utc(const QDateTime &dt)
{
    return dt.toUTC().toString(QStringLiteral("yyyyMMdd'T'HHmmss'Z'"));
}

QString localTime(const QDateTime &dt)
{
    return dt.toString(QStringLiteral("HH:mm"));
}

// RFC 5545 3.1: lines longer than 75 octets are folded with CRLF + space,
// without splitting UTF-8 sequences.
QByteArray fold(const QString &line)
{
    const QByteArray utf8 = line.toUtf8();
    QByteArray out;
    int lineLength = 0;
    int i = 0;
    while (i < utf8.size()) {
        const unsigned char lead = static_cast<unsigned char>(utf8.at(i));
        int length = 1;
        if (lead >= 0xF0)
            length = 4;
        else if (lead >= 0xE0)
            length = 3;
        else if (lead >= 0xC0)
            length = 2;
        length = qMin(length, utf8.size() - i);
        if (lineLength + length > 75) {
            out.append("\r\n ");
            lineLength = 1;
        }
        out.append(utf8.constData() + i, length);
        lineLength += length;
        i += length;
    }
    out.append("\r\n");
    return out;
}

QString trackSuffix(const QString &planned, const QString &actual)
{
    const QString track = actual.isEmpty() ? planned : actual;
    return track.isEmpty() ? QString() : QStringLiteral(" (spoor %1)").arg(track);
}

} // namespace

QString IcsWriter::escapeText(const QString &text)
{
    QString out = text;
    out.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    out.replace(QLatin1Char(';'), QStringLiteral("\\;"));
    out.replace(QLatin1Char(','), QStringLiteral("\\,"));
    out.remove(QLatin1Char('\r'));
    out.replace(QLatin1Char('\n'), QStringLiteral("\\n"));
    return out;
}

QString IcsWriter::fileName(const Trip &trip)
{
    if (trip.legs.isEmpty())
        return QStringLiteral("reis.ics");
    const Leg &first = trip.legs.first();
    QString origin = first.originCode.isEmpty() ? first.originName : first.originCode;
    QString destination = trip.legs.last().destinationCode.isEmpty()
            ? trip.legs.last().destinationName : trip.legs.last().destinationCode;
    QString name = QStringLiteral("reis-%1-%2-%3.ics")
            .arg(origin, destination,
                 effective(first.originPlanned, first.originActual)
                     .toString(QStringLiteral("yyyyMMdd-HHmm")));
    for (int i = 0; i < name.size(); ++i) {
        const QChar c = name.at(i);
        if (!c.isLetterOrNumber() && c != QLatin1Char('-') && c != QLatin1Char('.'))
            name[i] = QLatin1Char('_');
    }
    return name;
}

QByteArray IcsWriter::tripToIcs(const Trip &trip, const QDateTime &stamp)
{
    if (trip.legs.isEmpty())
        return QByteArray();

    const Leg &first = trip.legs.first();
    const Leg &last = trip.legs.last();
    const QDateTime start = effective(first.originPlanned, first.originActual);
    const QDateTime end = effective(last.destinationPlanned, last.destinationActual);
    if (!start.isValid() || !end.isValid())
        return QByteArray();

    QStringList description;
    for (const Leg &leg : trip.legs) {
        if (!leg.transferMessage.isEmpty())
            description << leg.transferMessage;
        const QString train = leg.categoryName.isEmpty() ? leg.name : leg.categoryName;
        description << QStringLiteral("%1 %2%3")
                       .arg(localTime(effective(leg.originPlanned, leg.originActual)),
                            leg.originName,
                            trackSuffix(leg.originPlannedTrack, leg.originActualTrack));
        description << (leg.direction.isEmpty()
                        ? QStringLiteral("  %1").arg(train)
                        : QStringLiteral("  %1 richting %2").arg(train, leg.direction));
        description << QStringLiteral("%1 %2%3")
                       .arg(localTime(effective(leg.destinationPlanned, leg.destinationActual)),
                            leg.destinationName,
                            trackSuffix(leg.destinationPlannedTrack, leg.destinationActualTrack));
    }
    if (!trip.shareUrl.isEmpty())
        description << QString() << trip.shareUrl;

    const QString uidSource = trip.uid.isEmpty() ? trip.ctxRecon : trip.uid;
    const QString uid = QString::fromLatin1(
                QCryptographicHash::hash(uidSource.toUtf8() + utc(start).toUtf8(),
                                         QCryptographicHash::Sha1).toHex())
            + QStringLiteral("@harbour-reisplanner");

    QByteArray out;
    out += fold(QStringLiteral("BEGIN:VCALENDAR"));
    out += fold(QStringLiteral("VERSION:2.0"));
    out += fold(QStringLiteral("PRODID:-//harbour-reisplanner//NL"));
    out += fold(QStringLiteral("METHOD:PUBLISH"));
    out += fold(QStringLiteral("BEGIN:VEVENT"));
    out += fold(QStringLiteral("UID:") + uid);
    out += fold(QStringLiteral("DTSTAMP:") + utc(stamp));
    out += fold(QStringLiteral("DTSTART:") + utc(start));
    out += fold(QStringLiteral("DTEND:") + utc(end));
    out += fold(QStringLiteral("SUMMARY:") + escapeText(
                    QStringLiteral("Trein %1 → %2").arg(first.originName, last.destinationName)));
    out += fold(QStringLiteral("LOCATION:") + escapeText(
                    first.originName + trackSuffix(first.originPlannedTrack, first.originActualTrack)));
    out += fold(QStringLiteral("DESCRIPTION:") + escapeText(description.join(QLatin1Char('\n'))));
    if (!trip.shareUrl.isEmpty())
        out += fold(QStringLiteral("URL:") + trip.shareUrl);
    out += fold(QStringLiteral("BEGIN:VALARM"));
    out += fold(QStringLiteral("ACTION:DISPLAY"));
    out += fold(QStringLiteral("DESCRIPTION:") + escapeText(
                    QStringLiteral("Trein naar %1").arg(last.destinationName)));
    out += fold(QStringLiteral("TRIGGER:-PT15M"));
    out += fold(QStringLiteral("END:VALARM"));
    out += fold(QStringLiteral("END:VEVENT"));
    out += fold(QStringLiteral("END:VCALENDAR"));
    return out;
}
