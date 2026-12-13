#ifndef NSMODELS_H
#define NSMODELS_H

#include "nstypes.h"

#include <QAbstractListModel>
#include <QVariantMap>

QString formatTime(const QDateTime &dateTime);
QString formatDuration(int minutes);

// Colloquial names that NS does not list as synonyms (e.g. "Mokum").
QStringList stationAliases(const QString &code);
QString stationTypeText(const QString &stationType);

class StationModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
public:
    enum Roles {
        CodeRole = Qt::UserRole + 1,
        NameRole,
        UicCodeRole,
        CountryRole,
        SynonymsRole,
        FavouriteRole,
        MatchedNameRole,
        StationTypeRole
    };

    explicit StationModel(QObject *parent = 0);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setStations(const QList<Station> &stations);
    QList<Station> allStations() const;
    const Station *findByCode(const QString &code) const;

    QString filter() const;
    void setFilter(const QString &filter);

    int maxResults() const;
    void setMaxResults(int max);

    QStringList favourites() const;
    void setFavourites(const QStringList &codes);

signals:
    void countChanged();
    void filterChanged();

private:
    void applyFilter();

    QList<Station> m_all;
    QList<int> m_visible;
    QStringList m_matched;
    QStringList m_favourites;
    QString m_filter;
    int m_maxResults;
};

class DepartureModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles {
        DirectionRole = Qt::UserRole + 1,
        TrainNameRole,
        LineNumberRole,
        CategoryRole,
        CategoryNameRole,
        PlannedTimeRole,
        ActualTimeRole,
        TimeTextRole,
        DelayMinutesRole,
        TrackRole,
        TrackChangedRole,
        CancelledRole,
        MessagesRole,
        RouteRole
    };

    explicit DepartureModel(QObject *parent = 0);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setDepartures(const QList<Departure> &departures);
    QList<Departure> departures() const;
    void clear();

signals:
    void countChanged();

private:
    QList<Departure> m_items;
};

class TripModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles {
        DepartureTimeRole = Qt::UserRole + 1,
        ArrivalTimeRole,
        DepartureDelayRole,
        ArrivalDelayRole,
        DurationTextRole,
        DurationMinutesRole,
        TransfersRole,
        StatusRole,
        CancelledRole,
        CrowdForecastRole,
        OptimalRole,
        DepartureTrackRole,
        ProductsRole,
        PriceRole,
        LegsRole
    };

    explicit TripModel(QObject *parent = 0);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setTrips(const QList<Trip> &trips);
    void prependTrips(const QList<Trip> &trips);
    void appendTrips(const QList<Trip> &trips);
    void clear();
    QList<Trip> trips() const;

    // Full trip as a map (including legs) for detail pages.
    Q_INVOKABLE QVariantMap get(int row) const;

    static QVariantMap tripToMap(const Trip &trip);
    static QVariantMap legToMap(const Leg &leg);

signals:
    void countChanged();

private:
    QList<Trip> withoutDuplicates(const QList<Trip> &trips) const;

    QList<Trip> m_items;
};

class DisruptionModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles {
        TitleRole = Qt::UserRole + 1,
        TypeRole,
        PeriodRole,
        SituationRole,
        CauseRole,
        AdviceRole,
        AlternativeTransportRole,
        AdditionalTravelTimeRole,
        ActiveRole,
        ImpactRole
    };

    explicit DisruptionModel(QObject *parent = 0);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setDisruptions(const QList<Disruption> &disruptions);
    void clear();

signals:
    void countChanged();

private:
    QList<Disruption> m_items;
};

class FacilityModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(QString stationCode READ stationCode NOTIFY stateChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)
public:
    enum Roles {
        NameRole = Qt::UserRole + 1,
        CategoryRole,
        FirstInCategoryRole,
        DescriptionRole,
        OpenStateRole,
        OpeningTextRole,
        TodayHoursRole,
        UrlRole,
        RentalBikesRole
    };

    explicit FacilityModel(QObject *parent = 0);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    // Sorted by category (Services first), then by name.
    void setFacilities(const QList<Facility> &facilities);
    QList<Facility> facilities() const;
    void clear();

    QString stationCode() const;
    bool loading() const;
    QString error() const;
    void setState(const QString &stationCode, bool loading, const QString &error);

    // Overridable for tests; defaults to today.
    void setToday(int dayOfWeek);

signals:
    void countChanged();
    void stateChanged();

private:
    QList<Facility> m_items;
    QString m_stationCode;
    bool m_loading;
    QString m_error;
    int m_today;
};

// Next departures for each favourite station.
class FavouritesModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QString lastUpdated READ lastUpdated NOTIFY lastUpdatedChanged)
public:
    enum Roles {
        CodeRole = Qt::UserRole + 1,
        NameRole,
        DeparturesRole,
        ErrorRole,
        LoadingRole
    };

    static const int kDeparturesPerStation = 3;

    explicit FavouritesModel(QObject *parent = 0);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    // Keeps the departures of stations that stay in the list.
    void setStations(const QList<QPair<QString, QString> > &codesAndNames);
    QStringList codes() const;
    void setLoading(const QString &code, bool loading);
    void setDepartures(const QString &code, const QList<Departure> &departures);
    void setError(const QString &code, const QString &error);

    bool loading() const;
    QString lastUpdated() const;

signals:
    void countChanged();
    void loadingChanged();
    void lastUpdatedChanged();

private:
    struct Entry {
        QString code;
        QString name;
        QList<Departure> departures;
        QString error;
        bool loading = false;
    };
    int indexOf(const QString &code) const;
    void changed(int row);

    QList<Entry> m_items;
    QString m_lastUpdated;
    bool m_loading;
};

#endif // NSMODELS_H
