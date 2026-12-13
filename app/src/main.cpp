#include <QGuiApplication>
#include <QQuickView>
#include <QQmlContext>
#include <QScopedPointer>
#include <QtQml>

#include <sailfishapp.h>

#include "nsmodels.h"
#include "planner.h"

int main(int argc, char *argv[])
{
    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    app->setOrganizationName(QStringLiteral("harbour-reisplanner"));
    app->setApplicationName(QStringLiteral("harbour-reisplanner"));

    const char *uri = "harbour.reisplanner";
    const QString reason = QStringLiteral("Models are provided by the planner");
    qmlRegisterUncreatableType<StationModel>(uri, 1, 0, "StationModel", reason);
    qmlRegisterUncreatableType<DepartureModel>(uri, 1, 0, "DepartureModel", reason);
    qmlRegisterUncreatableType<TripModel>(uri, 1, 0, "TripModel", reason);
    qmlRegisterUncreatableType<DisruptionModel>(uri, 1, 0, "DisruptionModel", reason);
    qmlRegisterUncreatableType<FacilityModel>(uri, 1, 0, "FacilityModel", reason);
    qmlRegisterUncreatableType<FavouritesModel>(uri, 1, 0, "FavouritesModel", reason);

    Planner planner;
    planner.loadStations(false);

    QScopedPointer<QQuickView> view(SailfishApp::createView());
    view->rootContext()->setContextProperty(QStringLiteral("planner"), &planner);
    view->setSource(SailfishApp::pathToMainQml());
    view->show();

    return app->exec();
}
