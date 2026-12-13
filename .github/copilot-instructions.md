# Instructions for this project

Sailfish OS app "Reisplanner" (`harbour-reisplanner`): NS trip planner, departure board and disruptions.

- Qt 5.6 only. No newer Qt APIs, C++11/14 at most.
- Layout: `core/` (Qt Core/Network only, static lib), `app/` (Silica QML UI), `tests/` (Qt Test), `rpm/`, `scripts/`.
- Parse JSON in `core/` (`NsParser`); expose list models to QML with `QAbstractListModel`; QML talks to the `planner` context property (`core/planner.h`).
- UI: Silica components only (`Page`, `SilicaListView`, `PullDownMenu`), no Qt Quick Controls. QML imports: `QtQuick 2.0`, `Sailfish.Silica 1.0`.
- API: NS Reisinformatie, spec in `../ns-open-api.json`. Send the key as the `Ocp-Apim-Subscription-Key` header.
- The API key comes from the `NSAPI_KEY` environment variable (desktop) or the Settings page. Never hardcode or commit it.
- Tests run against a fake HTTP server on localhost (`tests/fakeserver.*`) serving `sample_data/*.json`. No real network in tests.
- Build/test commands: `scripts/test-desktop.sh` (desktop tests), `scripts/build.sh <arch>` (RPM, SDK 5.2.0.15), `scripts/deploy.sh`.
- Sailjail permission: `Internet` only.
- Keep changes small and show a plan before large changes.
