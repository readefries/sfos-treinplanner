# Reisplanner (harbour-reisplanner)

Sailfish OS trip planner for the Dutch railways (NS), using the
[NS Reisinformatie API](https://apiportal.ns.nl/) (spec: `../ns-open-api.json`).

- **Plan a trip**: from/to station search, leave now or at a chosen date/time, depart-at or arrive-by, earlier/later pages.
- **Trip details**: legs, tracks (changes highlighted), delays, transfer time, crowd forecast, price and punctuality.
- **Add to calendar**: pull-down on trip details saves an `.ics` (with a 15-minute reminder) to `~/Downloads` and opens the Calendar import. Needs the Sailjail `Downloads` permission.
- **Station search by common names**: NS synonyms ("Den Bosch", "'s-Gravenhage", "Ljouwert"), extra nicknames ("Mokum", "Dordt", "Utreg"; `stationAliases()` in `core/nsmodels.cpp`), spaces/apostrophes ignored ("denbosch"), trailing "CS" ignored. Shows which name matched.
- **Station info**: type, tracks, travel assistance, nicknames, and facilities/shops from the NS Places API (open now, today's hours, OV-fiets bikes available), links to ns.nl and OpenStreetMap, plan from/to here.
- **Favourites**: star stations in the picker, on station info or departures; they come first in the picker and the planner page shows their next 3 departures (refreshed every minute while visible).
- **Departures**: live board per station, auto-refresh every 30 s.
- **Disruptions**: maintenance and disruptions per station.
- **Cover**: next trip with track; refresh action. Recent trips are remembered.

## Layout

```text
core/      Qt Core/Network static lib: NsClient, NsParser, list models, Planner (QML facade)
app/       Silica QML UI, main.cpp, .desktop (Sailjail: Internet only), icons
tests/     Qt Test suite + FakeServer serving sample_data/*.json (no real network)
rpm/       harbour-reisplanner.spec
scripts/   build.sh, test-desktop.sh, deploy.sh, Containerfile.desktop
```

## API key

Get a free key at <https://apiportal.ns.nl> (subscribe to the *Ns-App* product).
It is sent as the `Ocp-Apim-Subscription-Key` header and is never stored in the code or the RPM.

- Desktop/dev: `export NSAPI_KEY=...` (overrides the setting).
- Device: enter it on the **Settings** page (stored in `~/.config/harbour-reisplanner/`).
- `NSAPI_BASE_URL` overrides the API base URL (tests and fake servers).

## Build and test

| What | Command | Notes |
|---|---|---|
| Desktop tests (fast loop) | `scripts/test-desktop.sh` | Fedora 41 + Qt 5 container image `localhost/harbour-reisplanner-desktop`, built from `scripts/Containerfile.desktop` |
| RPM (Qt 5.6, device) | `scripts/build.sh [aarch64\|armv7hl\|i486]` | Image `docker.io/coderus/sailfishos-platform-sdk:5.2.0.15`, target `SailfishOS-5.2.0.15-<arch>`, `mb2 build`; output in `RPMS/` |
| Install on device | `DEVICE=defaultuser@<ip> scripts/deploy.sh [arch]` | stops the running app (`pkill`), `devel-su rpm -Uvh --force` (asks for the developer mode password), then starts the app |

Override the SDK with `SDK_RELEASE=5.1.0.11 scripts/build.sh`; the container engine with `CONTAINER_ENGINE=docker`.
The desktop build uses newer Qt, so always confirm Qt 5.6 compatibility with `scripts/build.sh`.

Logs on the device: `ssh defaultuser@<ip> 'journalctl -f | grep harbour-reisplanner'`.
