#include "nsmodels.h"

#include <QtAlgorithms>
#include <algorithm>

QString formatTime(const QDateTime &dateTime)
{
    return dateTime.isValid() ? dateTime.toString(QStringLiteral("HH:mm")) : QString();
}

QStringList stationAliases(const QString &code)
{
    static QHash<QString, QStringList> aliases;
    if (aliases.isEmpty()) {
        aliases.insert(QStringLiteral("ASD"), QStringList() << QStringLiteral("Mokum") << QStringLiteral("A'dam"));
        aliases.insert(QStringLiteral("RTD"), QStringList() << QStringLiteral("R'dam"));
        aliases.insert(QStringLiteral("GVC"), QStringList() << QStringLiteral("Hofstad"));
        aliases.insert(QStringLiteral("UT"), QStringList() << QStringLiteral("Utreg"));
        aliases.insert(QStringLiteral("HT"), QStringList() << QStringLiteral("Bossche"));
        aliases.insert(QStringLiteral("EHV"), QStringList() << QStringLiteral("Lampegat"));
        aliases.insert(QStringLiteral("TB"), QStringList() << QStringLiteral("Kruikenstad"));
        aliases.insert(QStringLiteral("LEDN"), QStringList() << QStringLiteral("Sleutelstad"));
        aliases.insert(QStringLiteral("HLM"), QStringList() << QStringLiteral("Spaarnestad"));
        aliases.insert(QStringLiteral("DDR"), QStringList() << QStringLiteral("Dordt"));
        aliases.insert(QStringLiteral("NM"), QStringList() << QStringLiteral("Nimma"));
        aliases.insert(QStringLiteral("MT"), QStringList() << QStringLiteral("Mestreech"));
        aliases.insert(QStringLiteral("GN"), QStringList() << QStringLiteral("Grunn") << QStringLiteral("Grunnen"));
        aliases.insert(QStringLiteral("SHL"), QStringList() << QStringLiteral("Airport") << QStringLiteral("Amsterdam Airport"));
    }
    return aliases.value(code.toUpper());
}

QString stationTypeText(const QString &stationType)
{
    if (stationType == QLatin1String("MEGA_STATION"))
        return QObject::tr("Major station");
    if (stationType == QLatin1String("KNOOPPUNT_INTERCITY_STATION"))
        return QObject::tr("Intercity hub");
    if (stationType == QLatin1String("INTERCITY_STATION"))
        return QObject::tr("Intercity station");
    if (stationType == QLatin1String("KNOOPPUNT_SNELTREIN_STATION"))
        return QObject::tr("Express train hub");
    if (stationType == QLatin1String("SNELTREIN_STATION"))
        return QObject::tr("Express train station");
    if (stationType == QLatin1String("KNOOPPUNT_STOPTREIN_STATION"))
        return QObject::tr("Local train hub");
    if (stationType == QLatin1String("STOPTREIN_STATION"))
        return QObject::tr("Local train station");
    if (stationType == QLatin1String("FACULTATIEF_STATION"))
        return QObject::tr("Occasional stop");
    return QString();
}

QString formatDuration(int minutes)
{
    if (minutes <= 0)
        return QString();
    return QStringLiteral("%1:%2").arg(minutes / 60).arg(minutes % 60, 2, 10, QLatin1Char('0'));
}

namespace {

QString normalize(const QString &text)
{
    const QString decomposed = text.normalized(QString::NormalizationForm_D).toLower();
    QString result;
    result.reserve(decomposed.size());
    for (int i = 0; i < decomposed.size(); ++i) {
        const QChar c = decomposed.at(i);
        if (c.isLetterOrNumber() || c.isSpace())
            result.append(c);
        else if (c == QLatin1Char('-') || c == QLatin1Char('/') || c == QLatin1Char('.'))
            result.append(QLatin1Char(' '));
    }
    return result.simplified();
}

QString compact(const QString &normalized)
{
    QString out = normalized;
    out.remove(QLatin1Char(' '));
    return out;
}

// Lower is better; -1 means no match.
int nameScore(const QString &hay, const QString &needle, bool officialName)
{
    if (hay.startsWith(needle))
        return officialName ? 1 : 2;
    if (hay.contains(QLatin1Char(' ') + needle))
        return 3;
    // "denbosch", "shertogenbosch": ignore spaces and punctuation.
    if (needle.size() >= 3 && compact(hay).startsWith(compact(needle)))
        return 3;
    if (hay.contains(needle))
        return 4;
    return -1;
}

// Returns the best score and sets *matched to the synonym or alias that
// matched when that is not one of the station's own names.
int matchScore(const Station &s, const QString &needle, QString *matched)
{
    matched->clear();
    if (normalize(s.code) == needle)
        return 0;
    QStringList names;
    names << s.name << s.mediumName << s.shortName << s.synonyms << stationAliases(s.code);
    int best = -1;
    int bestIndex = -1;
    for (int i = 0; i < names.size(); ++i) {
        const int score = nameScore(normalize(names.at(i)), needle, i == 0);
        if (score >= 0 && (best < 0 || score < best)) {
            best = score;
            bestIndex = i;
        }
    }
    if (best < 0) {
        // "Zwolle CS": retry without a trailing centraal/cs/c.
        static const QStringList suffixes = QStringList()
                << QStringLiteral(" centraal") << QStringLiteral(" cs") << QStringLiteral(" c");
        for (const QString &suffix : suffixes) {
            if (needle.endsWith(suffix) && needle.size() > suffix.size()) {
                const int score = matchScore(s, needle.left(needle.size() - suffix.size()), matched);
                return score < 0 ? -1 : score + 1;
            }
        }
        return -1;
    }
    // Tell the user why a station matched when its official name doesn't.
    if (bestIndex > 0 && nameScore(normalize(s.name), needle, true) < 0)
        *matched = names.at(bestIndex);
    return best;
}

} // namespace

// StationModel

StationModel::StationModel(QObject *parent)
    : QAbstractListModel(parent)
    , m_maxResults(50)
{
}

int StationModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_visible.size();
}

QVariant StationModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_visible.size())
        return QVariant();
    const Station &s = m_all.at(m_visible.at(index.row()));
    switch (role) {
    case FavouriteRole: return m_favourites.contains(s.code);
    case MatchedNameRole: return m_matched.value(index.row());
    case StationTypeRole: return s.stationType;
    case CodeRole: return s.code;
    case NameRole: return s.name;
    case UicCodeRole: return s.uicCode;
    case CountryRole: return s.country;
    case SynonymsRole: return s.synonyms.join(QStringLiteral(", "));
    }
    return QVariant();
}

QHash<int, QByteArray> StationModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[CodeRole] = "code";
    roles[NameRole] = "name";
    roles[UicCodeRole] = "uicCode";
    roles[CountryRole] = "country";
    roles[SynonymsRole] = "synonyms";
    roles[FavouriteRole] = "favourite";
    roles[MatchedNameRole] = "matchedName";
    roles[StationTypeRole] = "stationType";
    return roles;
}

void StationModel::setStations(const QList<Station> &stations)
{
    m_all = stations;
    applyFilter();
}

QList<Station> StationModel::allStations() const
{
    return m_all;
}

const Station *StationModel::findByCode(const QString &code) const
{
    for (int i = 0; i < m_all.size(); ++i) {
        if (m_all.at(i).code.compare(code, Qt::CaseInsensitive) == 0)
            return &m_all.at(i);
    }
    return 0;
}

QString StationModel::filter() const
{
    return m_filter;
}

void StationModel::setFilter(const QString &filter)
{
    if (filter == m_filter)
        return;
    m_filter = filter;
    applyFilter();
    emit filterChanged();
}

int StationModel::maxResults() const
{
    return m_maxResults;
}

void StationModel::setMaxResults(int max)
{
    m_maxResults = max;
    applyFilter();
}

QStringList StationModel::favourites() const
{
    return m_favourites;
}

void StationModel::setFavourites(const QStringList &codes)
{
    if (codes == m_favourites)
        return;
    m_favourites = codes;
    applyFilter();
}

void StationModel::applyFilter()
{
    const int oldCount = m_visible.size();
    beginResetModel();
    m_visible.clear();
    m_matched.clear();

    const QString needle = normalize(m_filter);
    QList<QPair<int, int> > scored; // (score, index)
    QHash<int, QString> matchedNames;
    for (int i = 0; i < m_all.size(); ++i) {
        const Station &s = m_all.at(i);
        const int favourite = m_favourites.indexOf(s.code);
        int score;
        if (needle.isEmpty()) {
            // Favourites first, in the user's order.
            if (favourite >= 0)
                score = favourite - m_favourites.size();
            else if (s.country != QLatin1String("NL"))
                continue;
            else
                score = 0;
        } else {
            QString matched;
            score = matchScore(s, needle, &matched);
            if (score < 0)
                continue;
            if (!matched.isEmpty())
                matchedNames.insert(i, matched);
            // Same score: Dutch before foreign, favourites before others.
            score = score * 4 + (s.country == QLatin1String("NL") ? 0 : 2) + (favourite >= 0 ? 0 : 1);
        }
        scored << qMakePair(score, i);
    }

    const QList<Station> &all = m_all;
    std::stable_sort(scored.begin(), scored.end(), [&all](const QPair<int, int> &a, const QPair<int, int> &b) {
        if (a.first != b.first)
            return a.first < b.first;
        return QString::localeAwareCompare(all.at(a.second).name, all.at(b.second).name) < 0;
    });

    const int limit = needle.isEmpty() ? scored.size() : qMin(scored.size(), m_maxResults);
    for (int i = 0; i < limit; ++i) {
        m_visible << scored.at(i).second;
        m_matched << matchedNames.value(scored.at(i).second);
    }
    endResetModel();
    if (oldCount != m_visible.size())
        emit countChanged();
}

// DepartureModel

DepartureModel::DepartureModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int DepartureModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant DepartureModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_items.size())
        return QVariant();
    const Departure &d = m_items.at(index.row());
    switch (role) {
    case DirectionRole: return d.direction;
    case TrainNameRole: return d.trainName;
    case LineNumberRole: return d.lineNumber;
    case CategoryRole: return d.category;
    case CategoryNameRole: return d.categoryName;
    case PlannedTimeRole: return d.planned;
    case ActualTimeRole: return d.actual;
    case TimeTextRole: return formatTime(d.planned);
    case DelayMinutesRole: return d.delayMinutes();
    case TrackRole: return d.track();
    case TrackChangedRole: return d.trackChanged();
    case CancelledRole: return d.cancelled;
    case MessagesRole: return d.messages.join(QLatin1Char('\n'));
    case RouteRole: return d.routeStations.join(QStringLiteral(", "));
    }
    return QVariant();
}

QHash<int, QByteArray> DepartureModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[DirectionRole] = "direction";
    roles[TrainNameRole] = "trainName";
    roles[LineNumberRole] = "lineNumber";
    roles[CategoryRole] = "category";
    roles[CategoryNameRole] = "categoryName";
    roles[PlannedTimeRole] = "plannedTime";
    roles[ActualTimeRole] = "actualTime";
    roles[TimeTextRole] = "timeText";
    roles[DelayMinutesRole] = "delayMinutes";
    roles[TrackRole] = "track";
    roles[TrackChangedRole] = "trackChanged";
    roles[CancelledRole] = "cancelled";
    roles[MessagesRole] = "messages";
    roles[RouteRole] = "route";
    return roles;
}

void DepartureModel::setDepartures(const QList<Departure> &departures)
{
    const int oldCount = m_items.size();
    beginResetModel();
    m_items = departures;
    endResetModel();
    if (oldCount != m_items.size())
        emit countChanged();
}

QList<Departure> DepartureModel::departures() const
{
    return m_items;
}

void DepartureModel::clear()
{
    setDepartures(QList<Departure>());
}

// TripModel

TripModel::TripModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int TripModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant TripModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_items.size())
        return QVariant();
    const Trip &t = m_items.at(index.row());
    const bool hasLegs = !t.legs.isEmpty();
    switch (role) {
    case DepartureTimeRole: return hasLegs ? formatTime(t.legs.first().originPlanned) : QString();
    case ArrivalTimeRole: return hasLegs ? formatTime(t.legs.last().destinationPlanned) : QString();
    case DepartureDelayRole: return hasLegs ? t.legs.first().departureDelayMinutes() : 0;
    case ArrivalDelayRole: return hasLegs ? t.legs.last().arrivalDelayMinutes() : 0;
    case DurationTextRole: return formatDuration(t.actualDurationMinutes);
    case DurationMinutesRole: return t.actualDurationMinutes;
    case TransfersRole: return t.transfers;
    case StatusRole: return t.status;
    case CancelledRole: return t.isCancelled();
    case CrowdForecastRole: return t.crowdForecast;
    case OptimalRole: return t.optimal;
    case DepartureTrackRole: {
        if (!hasLegs)
            return QString();
        const Leg &l = t.legs.first();
        return l.originActualTrack.isEmpty() ? l.originPlannedTrack : l.originActualTrack;
    }
    case ProductsRole: {
        QStringList products;
        for (int i = 0; i < t.legs.size(); ++i) {
            const Leg &l = t.legs.at(i);
            if (l.travelType == QLatin1String("PUBLIC_TRANSIT"))
                products << (!l.lineNumber.isEmpty() ? l.lineNumber
                              : !l.category.isEmpty() ? l.category : l.name);
        }
        return products.join(QStringLiteral(" › "));
    }
    case PriceRole: return t.priceInCents;
    case LegsRole: return tripToMap(t).value(QStringLiteral("legs"));
    }
    return QVariant();
}

QHash<int, QByteArray> TripModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[DepartureTimeRole] = "departureTime";
    roles[ArrivalTimeRole] = "arrivalTime";
    roles[DepartureDelayRole] = "departureDelay";
    roles[ArrivalDelayRole] = "arrivalDelay";
    roles[DurationTextRole] = "durationText";
    roles[DurationMinutesRole] = "durationMinutes";
    roles[TransfersRole] = "transfers";
    roles[StatusRole] = "status";
    roles[CancelledRole] = "cancelled";
    roles[CrowdForecastRole] = "crowdForecast";
    roles[OptimalRole] = "optimal";
    roles[DepartureTrackRole] = "departureTrack";
    roles[ProductsRole] = "products";
    roles[PriceRole] = "priceInCents";
    roles[LegsRole] = "legs";
    return roles;
}

QList<Trip> TripModel::withoutDuplicates(const QList<Trip> &trips) const
{
    QList<Trip> result;
    for (int i = 0; i < trips.size(); ++i) {
        bool known = false;
        for (int j = 0; j < m_items.size() && !known; ++j)
            known = !trips.at(i).uid.isEmpty() && m_items.at(j).uid == trips.at(i).uid;
        if (!known)
            result << trips.at(i);
    }
    return result;
}

void TripModel::setTrips(const QList<Trip> &trips)
{
    const int oldCount = m_items.size();
    beginResetModel();
    m_items = trips;
    endResetModel();
    if (oldCount != m_items.size())
        emit countChanged();
}

void TripModel::prependTrips(const QList<Trip> &trips)
{
    const QList<Trip> fresh = withoutDuplicates(trips);
    if (fresh.isEmpty())
        return;
    beginInsertRows(QModelIndex(), 0, fresh.size() - 1);
    m_items = fresh + m_items;
    endInsertRows();
    emit countChanged();
}

void TripModel::appendTrips(const QList<Trip> &trips)
{
    const QList<Trip> fresh = withoutDuplicates(trips);
    if (fresh.isEmpty())
        return;
    beginInsertRows(QModelIndex(), m_items.size(), m_items.size() + fresh.size() - 1);
    m_items += fresh;
    endInsertRows();
    emit countChanged();
}

void TripModel::clear()
{
    setTrips(QList<Trip>());
}

QList<Trip> TripModel::trips() const
{
    return m_items;
}

QVariantMap TripModel::get(int row) const
{
    if (row < 0 || row >= m_items.size())
        return QVariantMap();
    return tripToMap(m_items.at(row));
}

QVariantMap TripModel::legToMap(const Leg &l)
{
    QVariantMap m;
    m.insert(QStringLiteral("name"), l.name);
    m.insert(QStringLiteral("lineNumber"), l.lineNumber);
    m.insert(QStringLiteral("direction"), l.direction);
    m.insert(QStringLiteral("category"), l.category);
    m.insert(QStringLiteral("categoryName"), l.categoryName);
    m.insert(QStringLiteral("travelType"), l.travelType);
    m.insert(QStringLiteral("crowdForecast"), l.crowdForecast);
    m.insert(QStringLiteral("originName"), l.originName);
    m.insert(QStringLiteral("originTime"), formatTime(l.originPlanned));
    m.insert(QStringLiteral("originDelay"), l.departureDelayMinutes());
    m.insert(QStringLiteral("originTrack"), l.originActualTrack.isEmpty() ? l.originPlannedTrack : l.originActualTrack);
    m.insert(QStringLiteral("originTrackChanged"), !l.originActualTrack.isEmpty() && l.originActualTrack != l.originPlannedTrack);
    m.insert(QStringLiteral("destinationName"), l.destinationName);
    m.insert(QStringLiteral("destinationTime"), formatTime(l.destinationPlanned));
    m.insert(QStringLiteral("destinationDelay"), l.arrivalDelayMinutes());
    m.insert(QStringLiteral("destinationTrack"), l.destinationActualTrack.isEmpty() ? l.destinationPlannedTrack : l.destinationActualTrack);
    m.insert(QStringLiteral("destinationTrackChanged"), !l.destinationActualTrack.isEmpty() && l.destinationActualTrack != l.destinationPlannedTrack);
    m.insert(QStringLiteral("intermediateStops"), l.intermediateStops);
    m.insert(QStringLiteral("transferMessage"), l.transferMessage);
    m.insert(QStringLiteral("cancelled"), l.cancelled || l.partCancelled);
    m.insert(QStringLiteral("changePossible"), l.changePossible);
    return m;
}

QVariantMap TripModel::tripToMap(const Trip &t)
{
    QVariantMap m;
    QVariantList legs;
    for (int i = 0; i < t.legs.size(); ++i)
        legs << legToMap(t.legs.at(i));
    m.insert(QStringLiteral("legs"), legs);
    m.insert(QStringLiteral("status"), t.status);
    m.insert(QStringLiteral("cancelled"), t.isCancelled());
    m.insert(QStringLiteral("transfers"), t.transfers);
    m.insert(QStringLiteral("durationText"), formatDuration(t.actualDurationMinutes));
    m.insert(QStringLiteral("crowdForecast"), t.crowdForecast);
    m.insert(QStringLiteral("priceInCents"), t.priceInCents);
    m.insert(QStringLiteral("punctuality"), t.punctuality);
    m.insert(QStringLiteral("shareUrl"), t.shareUrl);
    if (!t.legs.isEmpty()) {
        m.insert(QStringLiteral("originName"), t.legs.first().originName);
        m.insert(QStringLiteral("destinationName"), t.legs.last().destinationName);
        m.insert(QStringLiteral("departureTime"), formatTime(t.legs.first().originPlanned));
        m.insert(QStringLiteral("arrivalTime"), formatTime(t.legs.last().destinationPlanned));
        m.insert(QStringLiteral("departureDelay"), t.legs.first().departureDelayMinutes());
        m.insert(QStringLiteral("arrivalDelay"), t.legs.last().arrivalDelayMinutes());
    }
    return m;
}

// DisruptionModel

DisruptionModel::DisruptionModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int DisruptionModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant DisruptionModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_items.size())
        return QVariant();
    const Disruption &d = m_items.at(index.row());
    switch (role) {
    case TitleRole: return d.title;
    case TypeRole: return d.type;
    case PeriodRole: return d.period;
    case SituationRole: return d.situation;
    case CauseRole: return d.cause;
    case AdviceRole: return d.advice;
    case AlternativeTransportRole: return d.alternativeTransport;
    case AdditionalTravelTimeRole: return d.additionalTravelTime;
    case ActiveRole: return d.active;
    case ImpactRole: return d.impact;
    }
    return QVariant();
}

QHash<int, QByteArray> DisruptionModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[TitleRole] = "title";
    roles[TypeRole] = "type";
    roles[PeriodRole] = "period";
    roles[SituationRole] = "situation";
    roles[CauseRole] = "cause";
    roles[AdviceRole] = "advice";
    roles[AlternativeTransportRole] = "alternativeTransport";
    roles[AdditionalTravelTimeRole] = "additionalTravelTime";
    roles[ActiveRole] = "active";
    roles[ImpactRole] = "impact";
    return roles;
}

void DisruptionModel::setDisruptions(const QList<Disruption> &disruptions)
{
    const int oldCount = m_items.size();
    beginResetModel();
    m_items = disruptions;
    endResetModel();
    if (oldCount != m_items.size())
        emit countChanged();
}

void DisruptionModel::clear()
{
    setDisruptions(QList<Disruption>());
}

// FacilityModel

namespace {
int categoryRank(const QString &category)
{
    if (category == QLatin1String("Services"))
        return 0;
    if (category == QLatin1String("Eten & Drinken"))
        return 1;
    if (category == QLatin1String("Winkelen"))
        return 2;
    return 3;
}
}

FacilityModel::FacilityModel(QObject *parent)
    : QAbstractListModel(parent)
    , m_loading(false)
    , m_today(0)
{
}

int FacilityModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant FacilityModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_items.size())
        return QVariant();
    const Facility &f = m_items.at(index.row());
    switch (role) {
    case NameRole: return f.name;
    case CategoryRole: return f.category;
    case FirstInCategoryRole:
        return index.row() == 0 || m_items.at(index.row() - 1).category != f.category;
    case DescriptionRole:
        return f.locations > 1 ? tr("%n location(s)", "", f.locations) : f.description;
    case OpenStateRole: return f.openState;
    case OpeningTextRole: return f.openingText;
    case TodayHoursRole: return f.hoursOn(m_today > 0 ? m_today : QDate::currentDate().dayOfWeek());
    case UrlRole: return f.url;
    case RentalBikesRole: return f.rentalBikes;
    }
    return QVariant();
}

QHash<int, QByteArray> FacilityModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[NameRole] = "name";
    roles[CategoryRole] = "category";
    roles[FirstInCategoryRole] = "firstInCategory";
    roles[DescriptionRole] = "description";
    roles[OpenStateRole] = "openState";
    roles[OpeningTextRole] = "openingText";
    roles[TodayHoursRole] = "todayHours";
    roles[UrlRole] = "url";
    roles[RentalBikesRole] = "rentalBikes";
    return roles;
}

void FacilityModel::setFacilities(const QList<Facility> &facilities)
{
    const int oldCount = m_items.size();
    beginResetModel();
    m_items = facilities;
    std::stable_sort(m_items.begin(), m_items.end(), [](const Facility &a, const Facility &b) {
        const int ra = categoryRank(a.category);
        const int rb = categoryRank(b.category);
        if (ra != rb)
            return ra < rb;
        if (a.category != b.category)
            return a.category < b.category;
        return QString::localeAwareCompare(a.name, b.name) < 0;
    });
    endResetModel();
    if (oldCount != m_items.size())
        emit countChanged();
}

QList<Facility> FacilityModel::facilities() const { return m_items; }
void FacilityModel::clear() { setFacilities(QList<Facility>()); }
QString FacilityModel::stationCode() const { return m_stationCode; }
bool FacilityModel::loading() const { return m_loading; }
QString FacilityModel::error() const { return m_error; }
void FacilityModel::setToday(int dayOfWeek) { m_today = dayOfWeek; }

void FacilityModel::setState(const QString &stationCode, bool loading, const QString &error)
{
    if (stationCode == m_stationCode && loading == m_loading && error == m_error)
        return;
    m_stationCode = stationCode;
    m_loading = loading;
    m_error = error;
    emit stateChanged();
}

// FavouritesModel

FavouritesModel::FavouritesModel(QObject *parent)
    : QAbstractListModel(parent)
    , m_loading(false)
{
}

int FavouritesModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant FavouritesModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_items.size())
        return QVariant();
    const Entry &e = m_items.at(index.row());
    switch (role) {
    case CodeRole: return e.code;
    case NameRole: return e.name;
    case ErrorRole: return e.error;
    case LoadingRole: return e.loading;
    case DeparturesRole: {
        QVariantList list;
        for (const Departure &d : e.departures) {
            QVariantMap m;
            m.insert(QStringLiteral("time"), formatTime(d.planned));
            m.insert(QStringLiteral("delay"), d.delayMinutes());
            m.insert(QStringLiteral("direction"), d.direction);
            m.insert(QStringLiteral("track"), d.track());
            m.insert(QStringLiteral("trackChanged"), d.trackChanged());
            m.insert(QStringLiteral("cancelled"), d.cancelled);
            m.insert(QStringLiteral("category"), d.category);
            m.insert(QStringLiteral("lineNumber"), d.lineNumber);
            m.insert(QStringLiteral("trainName"), d.trainName);
            list << m;
        }
        return list;
    }
    }
    return QVariant();
}

QHash<int, QByteArray> FavouritesModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[CodeRole] = "code";
    roles[NameRole] = "name";
    roles[DeparturesRole] = "departures";
    roles[ErrorRole] = "error";
    roles[LoadingRole] = "loading";
    return roles;
}

void FavouritesModel::setStations(const QList<QPair<QString, QString> > &codesAndNames)
{
    QList<Entry> items;
    for (const QPair<QString, QString> &cn : codesAndNames) {
        const int existing = indexOf(cn.first);
        Entry e = existing >= 0 ? m_items.at(existing) : Entry();
        e.code = cn.first;
        e.name = cn.second;
        items << e;
    }
    const int oldCount = m_items.size();
    beginResetModel();
    m_items = items;
    endResetModel();
    if (oldCount != m_items.size())
        emit countChanged();
    setLoading(QString(), false);
}

QStringList FavouritesModel::codes() const
{
    QStringList result;
    for (const Entry &e : m_items)
        result << e.code;
    return result;
}

int FavouritesModel::indexOf(const QString &code) const
{
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).code == code)
            return i;
    }
    return -1;
}

void FavouritesModel::changed(int row)
{
    const QModelIndex i = index(row);
    emit dataChanged(i, i);
    bool any = false;
    for (const Entry &e : m_items)
        any = any || e.loading;
    if (any != m_loading) {
        m_loading = any;
        emit loadingChanged();
    }
}

void FavouritesModel::setLoading(const QString &code, bool loading)
{
    const int row = indexOf(code);
    if (row >= 0) {
        m_items[row].loading = loading;
        changed(row);
    } else if (code.isEmpty()) {
        bool any = false;
        for (const Entry &e : m_items)
            any = any || e.loading;
        if (any != m_loading) {
            m_loading = any;
            emit loadingChanged();
        }
    }
}

void FavouritesModel::setDepartures(const QString &code, const QList<Departure> &departures)
{
    const int row = indexOf(code);
    if (row < 0)
        return;
    Entry &e = m_items[row];
    e.departures = departures.mid(0, kDeparturesPerStation);
    e.error.clear();
    e.loading = false;
    changed(row);
    m_lastUpdated = QTime::currentTime().toString(QStringLiteral("HH:mm"));
    emit lastUpdatedChanged();
}

void FavouritesModel::setError(const QString &code, const QString &error)
{
    const int row = indexOf(code);
    if (row < 0)
        return;
    m_items[row].error = error;
    m_items[row].loading = false;
    changed(row);
}

bool FavouritesModel::loading() const { return m_loading; }
QString FavouritesModel::lastUpdated() const { return m_lastUpdated; }
