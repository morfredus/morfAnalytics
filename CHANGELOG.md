# Journal des versions - morfAnalytics

Le format s'inspire de [Keep a Changelog](https://keepachangelog.com/fr/1.1.0/)
et du [versionnage sémantique](https://semver.org/lang/fr/).

## [0.94.2] - 2026-12-25

### Fixed

- morfBeacon 0.9.1: a service moved to another port returns to its preferred port once it is free.

## [0.94.1] - 2026-12-24

### Changed

- **The HTTP port is now a preference.** When it is taken, the service listens on the first
  free port in 8788-9199 and announces it through morfBeacon instead of failing to start.
  morfBeacon vendored 0.9.0.

## [0.94.0] - 2026-12-20

### Added

- Photo page, **Configuration** tab: an "Indexation automatique" card changes how often morfPhoto indexes by itself, switches it off, or goes back to the server configuration (new relay `GET|POST /photo/settings` to morfPhoto 0.30.0 `/api/v1/settings`; the setting lives in morfPhoto, the page keeps nothing).

### Fixed

- The engine probe of the Photo page now targets the machine that is ticked (not the configured source) and gives up after 8 s: an unreachable configured morfPhoto no longer holds the page on "Chargement des données" for a minute, the full dataset path takes over.

## [0.93.0] - 2026-12-20

### Changed

- Photo page, **engine mode**: when one machine is selected and morfPhoto answers `POST /api/v1/analysis` (morfPhoto 0.29.0), the page no longer downloads the full dataset (4 MB and about 4 s for 26 000 photos). It receives the names only (cameras, lenses, contexts, keywords... about 5 KB, `GET /photo/data?light=1`) and every block of the Exploration and Tri et retouche tabs is computed by the Sillage engine with the current filters: overview, medians, bars by category and by range, top focal lengths, matrix, quick comparison, group comparison, camera chronology, map, drift, tables by year, camera, lens, context, subject and keyword. Filters, saved views, chips and clicks work as before (the page keeps its filter state, the engine receives it by label).
- Engine mode also handles the folder and place filters, which used to force the local calculation.
- The full-dataset path stays as the fallback and for several machines merged together, an older morfPhoto, or an engine that does not answer.
- Checked on 26 253 photos against the full-dataset calculation, same page text in both modes on the Exploration and Tri et retouche tabs (including a year filter, the comparisons and the drift): the only differences are the count of distinct focal lengths (275 against 279, the engine rounds to a thousandth of a millimetre) and the folder prefix added by the merge of machines.

## [0.92.0] - 2026-12-20

### Added

- Photo page: **Profil** and **Qualité** tabs, computed by the Sillage engine inside morfPhoto (nothing is calculated in the page). Profile: medians, development rates, what the practice shows (aperture, zoom ends, season, weekend, main camera), technique, habits, rhythm by year, month, weekday and hour, equipment, focal lengths really used, crop, and the same figures per context. Quality: for each field, how many photos have it known, absent or unusable. Both follow the page filters; a camera or lens the engine does not know under that name is listed instead of silently emptying the result. The tabs only show when morfPhoto answers `POST /api/v1/analysis` (morfPhoto 0.28.0).
- Exploration page: the median tiles, the analytical matrix and the comparison of filter groups are now computed by the Sillage engine (same filters, same buckets as the page). The local calculation is shown first and stays the fallback: it is used when the engine cannot reproduce the filters (folder, place, several machines ticked, a camera the engine does not know). Checked cell by cell against the local calculation on 26 253 photos: about 3 500 matrix cells and two group comparisons, no difference.
- Exploration page: the camera chronology, the map (cells and most photographed places, at the three cell sizes) and, on the Tri et retouche tab, the drift by year (average rating, share edited and rejected, keywords) are also calculated by the engine, with the same local fallback. Checked against the local calculation on 26 253 photos: map 38, 140 and 326 cells with no difference, 17 years of drift and the keyword table identical, the chronology identical except for the order of cameras with the same number of photos.
- `POST /photo/analysis` relays a request of the engine's contract to the chosen morfPhoto (`?source=<url>`, else the configured source).

### Changed

- A rating of 0 means "not rated" everywhere on the Photo page, as in Sillage: it counts as unknown, never as zero stars (average, rates, distributions, filters).
- A focal length, an aperture, a shutter speed or an ISO of 0 or less is an unusable value, not a measure (same rule as the engine). Before, a 0 pulled the medians down: a month of 2019 gave a median focal length of 14 mm instead of 15 mm.

## [0.91.1] - 2026-12-16

### Fixed

- Photo page: "Cannot read properties of undefined (reading 'size')" since 0.91.0. The snapshot of the filters used by the comparisons did not carry the new exposure mode and picture style filters.

## [0.91.0] - 2026-12-16

### Added

- Photo page: the shooting style. Two new dimensions, **Exposure mode** (manual, aperture priority, ...) and **Picture style** (the make's own name), with their cards next to the file type, as filters, in the matrix and in the saved views. They need morfPhoto 0.27.0 or later; with an older one they are hidden.
- Cameras now come from morfPhoto with their make ("Nikon Z6"): the camera filter and the excluded cameras of the configuration must be written with these names.

## [0.90.3] - 2026-12-09

### Fixed

- GitHub page stuck on loading since 0.90.2: the asset tooltip separator was a raw newline that broke the page script (syntax error). Versions are now joined with " | ".

## [0.90.2] - 2026-12-09

### Changed

- GitHub page: hovering a grouped asset row lists each version with its download count.

## [0.90.1] - 2026-12-09

### Changed

- GitHub page: "Téléchargements par asset" groups files of the same type across versions (version number stripped), shows the 8 most downloaded and folds the rest behind a link.

## [0.90.0] - 2026-12-09

### Added

- Weather page: an "À retenir" block under "En un coup d'œil", in plain sentences, warnings first: stale or failed collection (outdoor and indoor), local alerts (heat, dry air, fog, frost, fast pressure drop) and diagnosis levels, gap to the day's normal, indoor comfort with the inside/outside difference, reliability of the last forecasts, records broken in the last 3 days, incomplete days that weaken the statistics. A green line says so when no local alert is active.
- The temperature, humidity and pressure cards carry a small gauge.

### Changed

- The "À surveiller" line of the summary moved into the new block.

## [0.89.0] - 2026-12-09

### Added

- Monitor page: an "À retenir" block in plain sentences (machine offline or silent, temperature, average and peak CPU, memory and swap, full disk, recent reboot, heaviest services, builds and failures, incidents of the day, service crashes of the last 24 h, availability). Warnings come first; when nothing is wrong, a green verdict says so.
- Overview figures carry a gauge and a colour level (green, orange, red) for CPU, memory, temperature and storage, plus a help tooltip (ⓘ) explaining each one.
- New 90-day period button, now cheap thanks to the hourly aggregates.

## [0.88.0] - 2026-12-09

### Added

- GitHub page: an "À retenir" block at the top, in plain sentences computed on the selected period (views trend against the previous period, repository concentrating most views, dominant download platform, repositories with stale data, idle repositories, traffic peak, main referrer, recent alerts to look at). Warnings come first. The repository view has its own block (stale data, last release, most downloaded file, peak, referrer, top page).
- The four main figures (views, clones, downloads, stars) are larger, with a help tooltip (ⓘ) explaining what each one really counts.
- A small bar under each repository's views in the table shows its share against the most viewed repository.

### Changed

- Shorter, simpler introduction text on the GitHub page.

## [0.87.2] - 2026-12-09

### Changed

- GitHub page: downloads by platform are now a pie chart (largest slice pulled out, legend with counts and percentages, one colour per platform) instead of horizontal bars.

## [0.87.1] - 2026-12-09

### Fixed

- GitHub fallback poll is now asynchronous: one request in flight at a time, chained by callbacks, instead of nested event loops (up to 8 s per collector, 20 s per object, sequential). The old loops let timers and HTTP handlers re-enter the poll while it ran, and a `stop()` during a poll could close the store under it. A silent collector no longer holds back the others, a poll still running is never doubled by the next tick, and `stop()` aborts the request in flight. New test with a fake local collector (import, responsiveness with a silent collector, clean stop).

## [0.87.0] - 2026-12-08

### Changed

- Monitor store: completed hours are summarised into hourly aggregates (`sample_machine_hour`, `sample_service_hour`, kept without limit). Sums, counts and maxima give exactly the same averages and maxima as the raw rows (covered by a new test). The service-consumption view over 90 days read 4.7 M raw rows (12 s on the Pi, freezing the single-threaded service); it now reads about 20,000 aggregate rows. Series with at least one hour per point use the aggregates too. Catch-up after the update is spread over a few polls (12 h per poll).
- Monitor retention now runs hourly instead of daily, per machine so it uses the primary key instead of scanning the whole table, and never deletes an hour that is not aggregated yet.
- Monitor store: drop the unused `idx_ss_svc` index (smaller database, cheaper inserts).
- SiteWatch alert store: add indexes for the history, the retry queue and the recent-alert count.

## [0.86.3] - 2026-12-08

### Fixed

- GitHub store: add missing SQLite indexes (download snapshots by repository, collection runs by repository). Per-repository sums scanned ~128,000 rows per repository: the GitHub page took 2.6 s to load on the Pi, and each SiteWatch push to /github/ingest froze the single-threaded service for several seconds, which triggered the "morfAnalytics defaillant" alert (every hour or two, at :47). Indexes are created on open, no migration needed.

## [0.86.2] - 2026-12-07

### Fixed

- CI workflows regenerated: they now run on a push to any branch (dev, feature, merge into main) and on a v* tag whose commit has no successful run yet, and the packages of a release are downloaded from that run, never built locally.

## [0.86.1] - 2026-12-01

### Changed

- Comments and documentation no longer name the former sandbox folder `01-Travail` (renamed in the workspace): the examples now say "the sandbox folder". No code change.

## [0.86.0] - 2026-11-29

### Added

- **GitHub fallback from morfCollector** when SiteWatch stayed closed: `GitHubAnalyticsModule::poll()` reads the objects the collector has not yet seen consumed (`consumed=false`) and imports them without ever overwriting a day already provided by SiteWatch. The next SiteWatch publication purges the fallback objects whose last day (`period.to`) it covers, and a tombstone (`github_fallback_objects`) prevents re-importing them: no duplicate. SiteWatch stays the source of truth. Web logs have no fallback (they are only analysed through SiteWatch).

## [0.85.0] - 2026-11-27

### Added

- Country outlines as the background of the "Où - lieux" map. The 0.83.0 map had no background on purpose (no outside call), which made the clusters hard to place. The outlines (Natural Earth 1:110m, public domain, 288 contours, about 130 KB) are generated by `scripts/gen-world-outline.py` into `src/pages/WorldOutline.cpp`, embedded in the binary and served at `/photo/outline.json`: the page still contacts no outside server and the positions stay on the fleet. The outline is coarse (tens of kilometres of error), so at the 0.01 degree cell size it only gives a rough idea of the coast; there are no roads, cities or labels.

## [0.84.0] - 2026-11-27

### Added

- "Sélection" dimension (the "picked" flag set in Lightcraft, morfPhoto 0.23.0): a filter like the others (picked / not picked, unknown when no sidecar says), a card in the "Tri et retouche" tab, a "Retenues" tile, a "Retenues" row in both comparisons, the matrix rows and columns, and saved views. The multi-source merge carries the `picked` column. "Lightcraft" is named in the program card and the filters.

## [0.83.1] - 2026-11-27

### Changed

- The `dxo` program of morfPhoto 0.22.0 is shown as "DxO PhotoLab" in the program card, the filters, the matrix and the comparisons.

## [0.83.0] - 2026-11-27

### Added

- "Où - lieux" section on `/photo` (Exploration tab): a heat map of the geolocated photos drawn on a canvas, with no map background, so the page contacts no outside server and the positions stay on the fleet. The grid cell (1, 0.1 or 0.01 degree, chosen in the section) is a filter dimension like the others: a click on the map or on a row of "Lieux les plus photographiés" filters the whole page, several cells add up, and the chips and the comparison of groups describe the place. The map is computed without the place filter itself so the other cells stay visible. The cell is named by its south-west corner; changing the cell size clears the place filter. A place is not kept in a saved view (its label depends on the cell size).
- "Dérive sur le temps long" section in the "Tri et retouche" tab: mean rating per year, share edited and share rejected per year (line charts; a hollow point means fewer than 5 known photos that year), and a table of the share of each year's photos carrying each of the ten most used keywords. Each value is computed on the photos of the year whose value is known.
- The dataset is requested with `?with=library,gps` and the multi-source merge carries `latitude`, `longitude` and `gps_source` (re-indexed dictionary), with nulls for a morfPhoto that does not provide them. The section does not exist without positions.

## [0.82.0] - 2026-11-27

### Added

- Comparisons extended to the photo library. The quick comparison (one dimension, A against B) now takes the photographic context and subject, and with the library the program, the edit state and the rating; the comparison of groups of filters is unchanged in use. Both tables add the same rows on each side: mean rating (and how many photos are rated), share edited, share rejected, share with a keyword, most frequent labels, keywords and programs, each with its count of known photos. A value that no sidecar gives stays out of every rate and shows "-" when nothing is known.
- In the "Tri et retouche" tab: a "Contexte et sujet photographiques" section crossing the context and the subject with edit rate, reject rate and mean rating, and a "Comparer deux ensembles" section holding both comparisons (two years, two programs, two rating levels, two contexts, two rating periods through two groups of years). The per-value tables gain a "Rejetées" column.

## [0.81.0] - 2026-11-27

### Added

- "Tri et retouche" tab on `/photo`, fed by the photo library of morfPhoto 0.19.0 (`morfphoto-library/1`). It shows the rating distribution, the reject rate, the colour labels, the program behind each sidecar, the share of edited photos and the mean rating by year, camera body, lens and photographic context, and the most used keywords, with the denominator of known values on every card. It exists only when at least one selected morfPhoto provides the library.
- One filter system: rating, reject state, edit state, program, colour label and keyword are filter dimensions like the others, so a click anywhere filters the whole page, saved views keep them, and the comparison of groups describes them. Colour labels and keywords are multi-valued (a photo counts once per value, a known empty list stays distinct from unknown). The matrix gains rating, edit, reject and program as rows or columns and "mean rating" and "edit rate" as measures.
- The dataset is now requested with `?with=library` (single source, handoff and multi-source). The merge re-indexes the keyword, program and label dictionaries of each morfPhoto into global ones and writes nulls for the rows of a morfPhoto without the library; a morfPhoto without the option is unchanged.

## [0.80.0] - 2026-11-27

### Added

- API key for a morfPhoto that requires one (morfPhoto 0.18.0, `api_key`). The `photo` module takes `api_key` (every station) and `api_keys` (one per station, by host or `host:port`, the most precise wins) and sends `Authorization: Bearer` on every request: the periodic pull, the dataset of a station chosen with `?source=` and the consistency checks. A `401` is now reported as "morfPhoto requires / refuses the API key" instead of a bare network error. The keys are read from the configuration only and never appear in `/status` or `/modules`. With no key set nothing changes.

## [0.79.1] - 2026-11-26

### Fixed

- Windows package workflow: `git` is installed in the MSYS2 environment and the checkout is declared safe, so the packaging can prove the state of the sources ("build provenance is dirty=None ... Refusing to package").

## [0.79.0] - 2026-11-26

### Added

- GitHub Actions CI (`.github/workflows/ci.yml`): build and `ctest` on Ubuntu 24.04 (Qt 6.4), Linux arm64 and Windows (MSYS2 UCRT64) for every pull request and push to `main`/`dev`. `packages.yml` builds the `.deb` amd64, the `.deb` arm64 and the Windows packages as workflow artifacts on every push to `main`; `package-all.py` (morfTools) takes them for the released commit and builds locally only what is missing. Each target declares its artifact in `morfproject.json` (`package.ci`). Workflows are generated by morfTools `scripts/gen-ci-workflows.py`.

## [0.78.3] - 2026-11-18

### Changed

- README (en, fr): the Qt SQLite driver (`libqt6sql6-sqlite`) is listed with the runtime prerequisites.

## [0.78.2] - 2026-11-18

### Fixed

- Debian package: it now depends on `libqt6sql6-sqlite`. The SQLite driver of Qt is a plugin loaded at run time, so the automatic dependency detection (`dpkg-shlibdeps`) missed it and the package only pulled `libqt6sql6`. On a machine without the driver, the SQLite storage failed with "Driver not loaded". Declared as a runtime system dependency in `service.json` (not blocking: on Windows the driver is shipped by `windeployqt`).

## [0.78.1] - 2026-11-17

### Changed

- Vendored morfDeploy resynchronised to 0.22.0: on Windows, the build libraries are recognised under MSYS2 (UCRT64) and verified with pacman instead of reported as "no package for this platform".

## [0.78.0] - 2026-11-16

### Added

- **Site watch, referrers**: the "Provenance (référents)" table shows the type of each referrer (direct, search engine, social network, webmail, other site), the share of requests that were only resources (images, styles and scripts, fonts...), and a mail hint with its confidence. A new card lists the images loaded by mail clients. These fields come from SiteWatch 1.32.0; reports from an older SiteWatch still display, without them.

## [0.77.2] - 2026-11-07

### Changed

- Removed leftover references to the service skeleton (docs, comments, scripts).

## [0.77.1] - 2026-11-07

### Fixed

- MeteoHub collector: a `null` humidity or pressure (MeteoHub 1.62.0+) is stored as missing instead of being read as 0. An exact 0 % humidity (older hubs) is also discarded as implausible. Covered by the new `meteohubrow` test.

## [0.77.0] - 2026-11-07

### Security

- Write requests (POST, PUT, PATCH, DELETE) whose `Origin` header differs from `Host` are now refused with `403 {"error":"cross_origin_forbidden"}`, so a web page visited from the LAN can no longer purge data, forget a machine or change the alert settings. Clients without an `Origin` header (SiteWatch, morfMonitor, scripts, curl) are unaffected.
- `Access-Control-Allow-Origin: *` is no longer sent; no cross-origin browser client existed in the fleet.

### Fixed

- morfSync publication runs in batches of 40 days (oldest first), asynchronously and with a transfer timeout, instead of one blocking POST of the whole history after a restart; each batch is validated on its own.
- MeteoHub and forecast collectors treat a non-JSON or incomplete reply as `invalid response` (cursor not advanced, `last_sync_ts` kept) instead of a successful empty cycle. `last_sync_ts` now dates the last successful sync.
- `stop()` aborts in-flight collector and publisher requests before closing the databases, and late replies are ignored when the store is closed.
- Forgetting a machine is one SQL transaction with rollback; a database error now returns 500 instead of a partial deletion reported as success.
- The Photo practice file is written atomically (`QSaveFile`, `commit()` checked).
- HTTP server: connections that do not deliver a complete request within 15 s are dropped, at most 64 connections are kept open, and only one heavy route using a nested event loop (notification test, notification targets, Photo dataset) runs at a time (others get 503).

## [0.76.0] - 2026-11-04

### Fixed

- GitHub forks were always 0 for repositories received from SiteWatch (the publication did not carry them). They are now read from the payload; an older SiteWatch keeps the last known count.

### Added

- A "Forks" tile in the GitHub global view.

## [0.75.1] - 2026-11-02

### Fixed

- No functional change. The release tag has to land after the repository cleanup (tracked SQLite cache files, local `config/morfanalytics.json` and `scripts/linux/deploy-config.sh` removed from git), otherwise the packaging step refuses the artifacts ("artifact commit does not match source tag"); this is also the first version published with its arm64 package.

## [0.75.0] - 2026-10-15

### Added

- `/status` declares the running collection (MeteoHub IN/OUT measures, forecasts) as the
  generic `activity/1` object, so morfMonitor shows it in "Activités en cours".

### Changed

- Resync the vendored morfBeacon (0.8.0).

## [0.74.0] - 2026-10-15

### Added

- GitHub analysis page rebuilt: period presets (7, 14, 30, 90 days, all, or free dates) with
  comparison to the previous period, KPI tiles, a daily views/clones chart with tooltip, a
  repository table with sparklines, publication freshness and sortable columns, weekday profile,
  downloads per platform, top pages and traffic origins, and a per-repository detail view
  (assets, unique visitors window, forks).
- Configurable GitHub alerts, same engine as SiteWatch (shared storage, delivery tracking,
  retry, mute and morfNotify settings): views drop, views spike, clones spike, stale publication
  and new release. Thresholds, per-rule level/destinations and mutes live on the new
  `/github/settings` page. New `GET|POST /github/config`, `POST /github/config/mute`,
  `GET /github/alerts`.
- A "⋮" menu on each repository row: refresh, mute alerts for 7 days, and "Supprimer le dépôt et
  ses données" (`POST /github/delete`). Deletion removes traffic, releases, downloads, alerts and
  mutes of that repository in one transaction; other repositories are untouched. A repository
  reappears if SiteWatch keeps publishing it.
- `/github/data` now also returns per-repository downloads, daily uniques, sparkline series and
  aggregated top pages/referrers.

### Fixed

- Downloads and platform totals ignored the repository filter.

## [0.73.0] - 2026-10-15

### Added

- SiteWatch overview: a "⋮" menu at the end of each site row with "Mettre à jour" (reload) and
  "Supprimer le site et ses données". Deletion asks for confirmation, then removes the site's
  reports, alerts, alert baseline and per-site settings in one transaction; other sites are
  untouched. New `POST /sitewatch/delete` `{site_id}`. A site reappears if SiteWatch keeps
  publishing for it, so stop it on the SiteWatch side first.

## [0.72.2] - 2026-10-11

### Fixed

- Settings page: the notification test no longer says "accepted" when the delivery failed.
  morfNotify answers 202 before delivering, so a destination left on its example values
  (placeholder Telegram token, example SMTP server) looked fine. The test now compares
  morfNotify's failure counter before and after, and says when the delivery really failed.
- The proposed morfNotify address showed `127.0.0.1`, which is right for the service but reads as
  the user's own PC in a browser. It now shows the machine name and says it is the same machine
  as morfAnalytics.

### Added

- Unsaved changes are flagged in the settings bar and the browser warns before leaving the page.
  Muting a rule while there are unsaved edits is refused (it reloads the page).

## [0.72.1] - 2026-10-11

### Fixed

- Build on Debian/Raspberry Pi OS: `HttpServer.cpp` used `QEventLoop` without including it (the
  header came in indirectly with Qt on Windows, not with the Debian packages). 0.72.0 did not
  compile on the Pi.

## [0.72.0] - 2026-10-11

### Added

- Settings page `/sitewatch/settings`: no JSON to edit. Notifications (on/off, morfNotify
  address, minimum level, destinations, test button), detection (sensitivity, days judged,
  lateness thresholds, 500-error threshold, bot-share and AI-growth thresholds, reports kept
  per site), per-rule settings (active, level, sending, destinations, mute) and per-site
  overrides. All values are bounded when saved.
- Destinations: the list comes from morfNotify (`GET /targets`); global destinations and
  per-rule destinations (Telegram, mail...). Empty means morfNotify's own defaults.
- Reliable alert delivery: the real result of each send to morfNotify is recorded (sent,
  failed, pending, skipped, muted) and failures are retried every hour (5 attempts, 3 days).
- Mute (rule or all rules, for N days) from the settings page or from an alert card.
- Overview of all sites, CSV/JSON export of the daily series, likely broken links, hourly
  profile, rising and falling pages, new bots, and a `new_bot` alert rule.
- `/status` metrics: `sitewatch_sites`, `sitewatch_max_lag_days`, `sitewatch_alerts_24h`,
  `sitewatch_alert_delivery_backlog`.
- Report history is pruned to a configurable number per site (90 by default).
- `SiteWatchAlertStore` (persistence, tested on an in-memory database) and configurable
  `AlertConfig` in the pure `SiteWatchInsights` module.

### Changed

- Alert tables are created and migrated by `SiteWatchAlertStore`. Older alert rows keep their
  state (sent or skipped).

## [0.71.0] - 2026-10-10

### Added

- SiteWatch deep analysis page (`/sitewatch`), rewritten: filters (site, period presets or
  free dates, series, robot family, text), indicators compared with the previous period of
  the same length, daily chart with anomaly markers, anomalous days, weekday profile, HTTP
  status families and rankings. Filters live in the URL.
- `SiteWatchInsights`: pure, tested module (robust anomaly detection by median and MAD,
  window and previous-period comparison, robot families, alert rules).
- Alerts: rules on the last three complete days (silence of SiteWatch, 500 errors, attack
  and 404/403 spikes, traffic drop or surge, bot share, AI growth). Each situation has a
  stable key and is recorded and notified once. Warnings and errors go to morfNotify
  (`MORFNOTIFY_URL`, default `http://127.0.0.1:8789/notify`). The first evaluation of a site
  is a silent baseline. An hourly timer catches the silence of SiteWatch.
- Endpoints `GET /sitewatch/insights` and `GET /sitewatch/alerts`.
- Documentation: `docs/fr/SITEWATCH-ANALYSES.md`.

### Changed

- The old server-rendered SiteWatch page is removed (replaced by the new page).

## [0.70.0] - 2026-10-10

### Added

- SiteWatch page: each site card shows data freshness ("data up to <day>", number of days
  late from two days on, and when the report was received), from the new `source_up_to`
  field sent by SiteWatch 1.21.0. Older reports without it still display.

## [0.69.5] - 2026-10-10

### Changed

- **Hardened systemd unit**: `ProtectSystem=strict`, `ProtectHome=yes`, `PrivateTmp=yes`,
  `NoNewPrivileges=yes`. The service only writes under its `StateDirectory` (checked on pi4fred:
  every open file is there), and starts no process.

## [0.69.4] - 2026-10-10

### Changed

- Resync the vendored morfDeploy (0.21.2): `config push` skips identical files.

## [0.69.3] - 2026-10-10

### Changed

- Resync the vendored morfDeploy (0.21.1): `install`/`update` now copy `VERSION` next to the binary.

## [0.69.2] - 2026-10-10

### Changed

- **Docs**: the CSV export columns (names, units, states, reasons) and file names are now
  described in `docs/fr/INTERFACE-WEB.md`.

## [0.69.1] - 2026-10-10

### Changed

- **CSV export file names** now carry a local timestamp down to the second (several exports on
  the same day no longer collide) and say what was exported: `meteo-ensemble-<date>_<hhmmss>.csv`
  for the whole history, `meteo-periode-<source>-<date>_<hhmmss>.csv` for the displayed period.

## [0.69.0] - 2026-10-10

### Added

- **CSV export from the Graphs page.** Two buttons: "Exporter la période (CSV)" (displayed
  period and source) and "Export complet (CSV)" (whole cache, indoor + outdoor). New route
  `GET /meteohub/export?ctx=in|out|both&(hours=|from=&to=|all=1)`. One row per sample and source:
  local and UTC timestamps, Unix time, source, then for temperature, humidity and pressure the RAW
  value, its state (`valide`, `ecarte_auto`, `ecarte_manuel`, `reintegre`) and reason (`pic`,
  `bornes`, `demarrage`, `exclusion`, combinable with `+`), plus the source cold-boot mark and
  the types of overlapping weather annotations. Same qualification rules as the graphs.

## [0.68.3] - 2026-10-08

### Changed

- **Humidity is displayed with one decimal** (it was rounded to a whole number): graphs and tooltips,
  event and crossing values, sudden-variation delta, current-state card and diagnosis factors. The
  probe's DHT22 (now its humidity reference) resolves 0.1 %. Requires MeteoHub 1.59.1, whose
  `/api/history/raw` export used to round humidity to an integer: older samples already imported
  stay whole numbers.

## [0.68.2] - 2026-10-06

### Fixed

- **Graphs page: the header no longer flickers while scrolling.** Shrinking the sticky
  header changed the page height, which moved the scroll position and toggled the header
  again right at the threshold. The header now sits in a sticky holder whose height stays
  fixed (that of the full header), so shrinking it never shifts the content: no layout
  feedback loop, a single threshold.

## [0.68.1] - 2026-10-06

### Changed

- **Graphs page: more compact header.** The free period fields now sit on the same line as
  the fixed periods (6 h, 12 h...), and their redundant "displayed period" label is hidden
  while they are open. When scrolling down, the sticky header shrinks (description hidden,
  smaller margins) to leave room for the charts; it expands back at the top of the page.

## [0.68.0] - 2026-10-06

### Added

- **Weather quick view (analyses page).** The "At a glance" block now opens with three
  cards (temperature, humidity, pressure), each with its reading (trend, fog level), and
  takes its headline from the weather diagnosis instead of a bare temperature threshold.
- **Observed factors behind each diagnosis level.** `/meteohub/diagnosis` gains `factors`
  (precipitation, fog, frost): the checked criteria with their measured value and threshold.
  The page shows them as a tick list for every active level, instead of an unexplained
  level. No confidence percentage on purpose: it would be a made-up number without a
  calibration history.
- **Sudden local variation detector (`MeteoEvents`).** New `detectSuddenChanges` and
  `sudden_changes` in `/meteohub/events`: within 15 minutes, temperature and humidity move
  in opposite directions (>= 1.5 C and >= 8 points) while pressure stays within 0.5 hPa.
  It is reported as a measurement-quality finding, never as weather: the cause is left
  undetermined (cloud cover, sensor shading, local shower), with the dew point change as
  a hint. Shown as a shaded band and a line in the graphs events box, and as a "Measurement
  quality" note in the diagnosis card (last 6 hours).
- **Stacked graphs.** With several metrics selected, the graphs page now draws one chart
  per metric on a shared time axis (default), with a synchronized hover cursor and tooltip.
  The previous single overlaid chart stays available as "Superposés".

### Changed

- **"Indoor inertia model" renamed "Building reactivity"** (`indoor_inertia_model`, title
  only: the id and the maths are unchanged).

## [0.67.1] - 2026-10-04

### Fixed

- **Weather graphs: a metric keeps its color whatever the filter.** With a single metric
  selected, the curves used the OUT/IN source colors (blue/orange), so temperature was no
  longer orange. Now orange is always temperature, green humidity, purple pressure; indoor
  is drawn thinner and faded, as in the multi-metric view.

## [0.67.0] - 2026-10-03

### Changed

- **Weather diagnosis thresholds now adapt to the site's own history (step 3).** A new
  `Baseline` is built from 90 days of outdoor data: the distribution of 6 h changes
  observed at the same local hour (+-1 h). Each signal is scored as a robust z-score
  against that habit (active from |z| >= 1, "unusual for this hour" from |z| >= 2), so an
  evening humidity rise that happens every day no longer counts, and a much larger one
  is flagged. A new "inhabituelle" situation fires when two quantities are unusual, and
  the "air characteristics change" level now relies on unusual changes. The "why" list
  states the usual value for the hour. Fixed thresholds remain as a fallback when fewer
  than ~15 days of history exist for that hour. `/meteohub/diagnosis` gains `adaptive`,
  `unusual_signals` and per-signal `z`, `usual_6h`, `unusual`.

## [0.66.0] - 2026-10-03

### Added

- **"Diagnostic météorologique" section** on the analyses page, right under "Situation
  actuelle": primary situation, signal badges, "N concordant signals out of M",
  precipitation / fog / frost levels, air characteristics change, and a collapsible
  "Pourquoi cette analyse ?" with the figures behind the verdict. Reads
  `/meteohub/diagnosis`; hidden when no valid diagnosis is available.

## [0.65.0] - 2026-10-03

### Added

- **Weather diagnosis engine, steps 1 and 2.** New pure module `MeteoDiagnosis` that
  interprets the OUTDOOR series instead of adding metrics: dew point trends (1/3/6/12 h),
  dew point spread, absolute humidity and pressure feed a primary situation (stable,
  warming, cooling, humidification, drying, saturation, degradation, improvement) and
  qualitative levels (none/low/moderate/high) for precipitation, fog and frost, plus a
  "possible/probable air characteristics change". A real humidification requires dew
  point AND absolute humidity to rise, so a night-time RH rise caused by cooling alone is
  reported as cooling. Signal convergence ("4 of 5") and a numbers-based "why" list make
  every verdict explainable. No probability is produced. Exposed on
  `GET /meteohub/diagnosis` (optional window end). Covered by `test/meteodiagnosis_test.cpp`.
  Not yet: comparison with the usual behaviour at the same hour, UI section, AI layer.

## [0.64.0] - 2026-09-29

### Added

- **Source flags, and a "démarrage à froid" reason.** The collector reads the optional
  5th element of MeteoHub raw rows (1.54.0): a first measurement after a probe cold
  boot that the hub judged non-conforming. It is stored (`src_flags` column, added in
  place to existing caches, 0 = normal), carried by `Series::sourceFlags()`, and
  `MeteoQuality` excludes it on every channel with the new reason `demarrage`
  (`QualityColdBoot`). It shows as a grey cross on the Graphs, in *Points écartés*,
  and can be reintegrated per channel like any excluded point. The hub's verdict is
  applied as is: no local rule re-judges it.
- Tests: flag round trip in the cache (including an old-schema cache), exclusion on
  every channel, per-channel reintegration.

## [0.63.2] - 2026-09-29

### Changed

- **Vendored morfDeploy 0.21.0.** An update now brings the installed config fully up
  to the example: new keys also reach modules already present (matched by `id`),
  documentation comments follow the example, and keys a version declares in
  `removed_keys` (service.json) are deleted after a backup.
- `service.json` declares `modules[].altitude_m` in `removed_keys`: the next update
  removes the dead altitude setting (retired in 0.63.0) from the installed config.

## [0.63.1] - 2026-09-29

### Changed

- **Clearer "Purge totale" warning.** The cache is rebuilt only from what the device
  still holds: after a MeteoHub history reset or an SD card swap, older measurements
  exist only in this cache and a purge deletes them for good. The card, the two
  confirmations and the API note now say so, and list what is kept (annotations,
  reintegrated points, measurements on the device).

### Added

- Quality tests: a storm pressure drop (-6 hPa in 15 min), a 30-minute pressure step
  and a regular 10 hPa fall in one hour are never excluded.

## [0.63.0] - 2026-09-29

### Removed

- **`altitude_m` and every altitude correction.** MeteoHub (1.53.0) publishes
  pressure already reduced to sea level, with the altitude of each of its sensors.
  morfAnalytics analyses it as is: *Conditions actuelles*, *Tendance de pression* and
  *Zambretti* use the received pressure directly; `meteo::seaLevelPressure`, the
  `altitudeM` / `altitudeKnown` context and the "altitude non renseignee" notes are
  gone. No fallback: a leftover `altitude_m` in the config is ignored and logged at
  startup. Rule: the component that knows the physical reality of a measurement
  normalises it; analysis components never rebuild the installation.
- **Indoor/outdoor pressure crossings.** Both sensors sit in the same air and now
  publish comparable sea-level values: their curves crossing only reflects a sensor
  gap, not a weather event. `detectCrossings("pres")` returns nothing; temperature
  and humidity crossings are unchanged.

### Changed

- Pressure analyses output `pressure` (sea-level, as published by MeteoHub) instead
  of `pressure_sea_level`; `/status` no longer reports `altitude_m`.

## [0.62.0] - 2026-09-29

### Added

- **Reintegrate an excluded point.** Each isolated-spike / out-of-bounds row of
  *Points écartés* gets a *Réintégrer* button: the point is no longer excluded by
  the read-time qualification (analyses, events, graphs) and serves as a normal
  neighbour. Reintegrated points are listed below with *Écarter à nouveau*. Stored
  as service state (`meteo-kept-points.json`, next to the annotations), never in the
  cache, so they survive a purge. New `/data/cleanup` actions: `keep_point`,
  `unkeep_point`, `list_kept`.

### Removed

- **"Mesures aberrantes" card** and the `scan_faults` / `invalidate_faults` actions
  (with `SampleStore::invalidateOutliers`). The collector already rejects readings
  with a pressure outside 300-1200 hPa at import, so the scan always came back empty;
  it only served to clean history imported before that filter.

## [0.61.0] - 2026-09-29

### Added

- **Excluded points list** (Analyses page, *Maintenance avancée* > *Points écartés*).
  Lists every measurement the read-time qualification drops from the analyses
  (isolated spike, out of bounds, optionally "sonde hors conditions" periods) over
  24 h, 7 or 30 days, for both outdoor and indoor sources: date, source, metric,
  original value, reason. It reads `/meteohub/series` (same rules as the Graphs
  crosses), deduplicates repeated cache rows, and says when the 500-per-metric cap
  truncates the list.

## [0.60.0] - 2026-09-27

### Added

- **Shared dark / light theme on every page.** One palette (`src/pages/Theme.cpp`)
  replaces the five copies the pages carried, one of which followed the OS setting:
  the weather Analyses page showed white while every other page was dark, and the
  portal had no style at all. Dark is the default; a sun / moon icon right after the
  version switches to light. The choice is stored in the browser and applies to all
  pages, set before first paint (no white flash). Charts read their colours from the
  palette (`mfaColor("--name")`), with darker series colours in light mode so they
  stay readable; switching reloads the page so every chart is redrawn.
- **Uniform back navigation.** Every page (except the portal) starts with a return
  link to morfAnalytics. The weather pages (Analyses and Graphs) also offer a return
  to MeteoHub, the station they read, instead of MeteoHub only. Any web app opening
  a page can pass `?back=<url>&back_label=<name>` to get a return link to itself,
  kept for the visit (http/https only).
- The GitHub page now shows the service version like the others.

### Fixed

- **Crash (segfault) when leaving the Photo page early.** `/photo/data` (and the
  GitHub module) wait for the network in a nested event loop; if the browser closed
  the connection meanwhile (page change), the socket was deleted inside that loop and
  the final reply was written to freed memory. Reproduced reliably (open `/photo`,
  change page within a second). A socket is now only deleted once its request has
  been handled.

## [0.59.5] - 2026-09-27

### Changed

- Re-vendored morfBeacon to 0.7.2 (documentation-only release; `include/` and
  `src/` unchanged).

## [0.59.4] - 2026-09-27

### Changed

- Re-vendored morfDeploy to 0.20.7 (dead-code removal and punctuation only; no
  behaviour change).

## [0.59.3] - 2026-09-27

### Fixed

- **The READMEs claimed legacy `scripts/linux/` and `scripts/windows/` install
  scripts still worked.** None remain; the sentence is gone.

## [0.59.2] - 2026-09-27

### Changed

- Em dashes replaced by `-` in the project's own files (code comments, UI
  placeholders, docs), per the parc punctuation rule.

## [0.59.1] - 2026-09-27

### Fixed

- **Docs pointed state files at `/opt`.** Since 0.37.0 the `monitor`, `github` and
  `sitewatch-history` SQLite bases live in the state directory
  (`/var/lib/morfsystem/morfanalytics`), but the READMEs and `docs/fr/FILESYSTEM.md`
  still gave `/opt/morfanalytics/cache/...` and asked to pre-create that folder.
  FILESYSTEM.md now also carries the `/opt/.../cache` -> `/var/lib` migration.

### Added

- **HTTP API section in both READMEs**, listing every route (pages, JSON data,
  ingestion, `/api/monitor/activity`, `/api/monitor/forget`...). Nine of them were
  documented nowhere.

### Removed

- **Dead code:** the never-read daily means of `DayAggregate` (`tMean`, `hMean`,
  `pMean`) and the humidity/pressure accumulation that only fed them; the unused
  `matches()` and `countBy()` helpers of the Photo page script.

## [0.59.0] - 2026-09-27

### Fixed

- **Measurements skipped when the hub starts a new file mid-day.** The collector
  resumed each day at `MAX(idx)+1`, comparing only record counts. When the SD
  card or the hub board is replaced during a day, MeteoHub restarts that day's
  file at index 0, so its positions have nothing to do with the cached ones.
  Seen on 2026-09-27 after the production/bench hub swap: indoor 02:35 -> 03:08
  was never imported and the next records were stored as if they followed the
  old file; outdoor stopped importing entirely (the cache held more records for
  the day than the new file). The cache now tracks a **generation** per source
  file: `first_ts` from `/api/history/days` (timestamp of record 0, stable while
  a file grows) identifies it. When it changes, a new generation is read from
  index 0, and rows of older generations dated at or after the new `first_ts`
  (wrongly imported by position) are removed. Resume is `MAX(idx)+1` per (day,
  generation). No change needed on MeteoHub.

### Changed

- Cache schema: `sample` primary key is now `(day_key, gen, idx)`, plus a
  `day_source` table (current generation and `first_ts` per day). Existing
  caches are migrated in place on start (generation 0, nothing re-downloaded);
  the affected day is repaired on the next collection cycle.
- The morfSync daily summary revision is now the per-day sample count
  (`samplesPerDay`), which never decreases, instead of the resume position.
- Collector status reports `generation_switches` (days whose source file
  changed since start).
- New host test `samplestore_generations_test` replaying the 2026-09-27 case.

## [0.58.0] - 2026-09-26

### Added

- **Measurement quality, qualified on read, never destroyed.** New pure module
  `MeteoQuality` (host-tested, `meteoquality_test`): three cumulative reasons -
  outside physical bounds, **isolated spike** (a point off from BOTH close
  neighbours, same direction, beyond a threshold, while the neighbours agree with
  each other: a round trip, not a transition; neighbours within 15 min so a gap
  never makes a fake spike), and **manual exclusion** of outdoor measurements
  during a period annotated `sonde_hors_conditions` (probe indoors, on the bench,
  under test), which no automatic rule can tell apart from a real day where
  indoor and outdoor look alike. Cautious thresholds (3 °C, 12 %, 1.5 hPa),
  centralised in `QualityRules`.
- `SampleStore::setQualifier`: both caches qualify on read. `range()` and
  `rangeForDay()` read a 30-min padded window (edge points keep their
  neighbours), set flagged points to NaN, then crop; `rangeRaw()` returns raw
  data. Every analysis and `MeteoEvents` now works on qualified series without
  any change to their code; the cache itself is never modified. Indoor gets the
  automatic rules only; annotations only exclude outdoor data.
- `/meteohub/series` returns `suspects` ([ts, original value, reason]) for the
  window; the Graphs page draws them as grey crosses (reason on hover), a
  "Points écartés" checkbox hides them, and a quality line summarises the period.
- New annotation type `sonde_hors_conditions` ("Sonde hors conditions (mesures
  écartées)"), effective immediately, no restart.

### Checked on real data

- On a copy of the Pi cache (22-26/09): 3 outdoor points flagged over 5 days,
  none indoor - the bench probe frame mixed in at night (26/09 02:35) and the
  +7 hPa spike at the 15:07 flash. An exclusion annotation on the evening
  "probe indoors" slot drops the 26/09 crossings from 30 to 11. All 23 analyses
  run on qualified data.

## [0.57.0] - 2026-09-24

### Added

- **Free consultation period on the weather Graphs page.** Besides the sliding
  periods (6 h to 30 d, ending now), a "Période libre" button opens two
  day + time fields with a 5-minute step to look back at any past moment. Bounds
  are floored to 5 minutes, the span is capped at one year, a reversed or too
  short range is rejected with a plain message, and the chosen period is
  remembered by the browser. A fully past period is no longer reloaded every
  minute.
- `/meteohub/series` and `/meteohub/events` accept explicit `from`/`to` bounds
  (epoch seconds) in addition to `hours`; an invalid pair falls back to the
  sliding window. `eventsJson` now takes `(from, to)` and reports both bounds;
  event detection still uses its upstream context margin, and never reads past
  `to`.

## [0.56.0] - 2026-09-21

### Added

- **Forecast reliability, read over several time windows.** The "forecast vs
  observed" card grew from a single-window snapshot into a proper follow-up of
  forecast quality. `analyzeForecastVsObserved` now reports, over 3/7/14/30-day
  sliding windows (overridable via `params["windows"]`), per temperature type
  (min/max): signed bias, mean absolute error (MAE), RMSE, and a 0..100
  reliability index derived from the MAE. Each window states the days compared,
  the date span and the coverage; the card also carries a reference headline and
  an evolution table across windows.
- **Reliability index and qualitative labels, honest and documented.** New pure,
  isolated-testable module `ForecastQuality` holds the whole quality maths:
  `accumulate` (bias/MAE/RMSE, non-finite errors ignored, never counted as zero),
  a linear-and-clamped `reliabilityIndex` (`100 * max(0, 1 - mae/maxMae)`, chosen
  to be trivial to explain rather than mathematically fancy), and a prudent
  `reliabilityLabel` with centralised MAE thresholds. The MAE in °C stays the
  reference indicator; the /100 index is only a re-reading of it, never a
  probability of a correct forecast. A window under three compared days is
  reported as "insufficient data" instead of an invented value.

### Changed

- **The card now has a dedicated renderer** with a clear hierarchy: MAE brought
  forward, index kept secondary, values grouped by category (period, max, min,
  quality), explicit units, an evolution table and collapsible details (last day
  compared, RMSE). Robust to missing forecasts, incomplete observations and
  implausible temperatures (guarded, not silently averaged in).

### Fixed

- **Data-completeness now infers the real cadence instead of assuming 1 sample per
  minute.** The météo probe moved from 1 measurement/min (1440/day) to 1 every
  5 min (288/day), so a full day of 221 samples was wrongly shown as 15 % complete
  instead of ~77 %. `analyzeDataQuality` now derives the expected count per day
  from the **median interval** between consecutive samples (86400 / cadence),
  robust to gaps and to any future cadence change; the note states the detected
  cadence. Exposes `cadence_minutes`.

## [0.55.1] - 2026-09-15

### Fixed

- **Events were zoom-dependent.** A regime/trend change could appear on the 12 h
  view but not on 6 h, because trend detection ran only on the displayed window and
  a change near the window's start lacked the prior context needed to establish its
  trend. `/meteohub/events` now detects on an analysis window padded with a
  context margin (6 h) before the displayed window, and returns only the events
  falling inside the displayed window, so the same real event shows consistently
  across zoom levels. Crossings are filtered the same way.

## [0.55.0] - 2026-09-15

### Changed

- **Graphs: free metric selection via checkboxes.** The "Afficher" dropdown
  (temperature / humidity / pressure / all) is replaced by checkboxes, so any
  combination can be plotted: a single quantity, a pair (temperature + humidity,
  humidity + pressure…) or all three. One quantity checked keeps the mono view
  (Indoor/Outdoor in two colours); two or more overlay the selected quantities,
  each with its own axis and colour (first selected on the left, the rest on the
  right). The selection is remembered (localStorage), migrating the previous
  single-choice setting. Unchecking all shows a hint instead of an empty plot.

## [0.54.0] - 2026-09-15

### Added

- **Temporal events as reusable analytical objects (shared source).** A new pure
  module `MeteoEvents` (same doctrine as `MeteoMath`: pure functions, no state, no
  JSON) is now the SINGLE source that computes three families of events, consumed
  identically by the Graphs page, the Analyse page and the new
  `GET /meteohub/events` endpoint:
  - **Value crossings** between the same quantity Indoor vs Outdoor (temperature,
    humidity, pressure): the instant the two become equal, with interpolated time
    and value and the crossing *sense* (outdoor rising above / falling below).
  - **Trend changes** of each outdoor quantity (rising / flat / falling), detected
    on hourly means with short segments merged, so noise is not turned into events.
  - **Regime changes**: several trend changes clustered in time, even across
    different quantities (a temporal relation, never inferred from graphical
    proximity).
- **Graphs: "Événements détectés" panel and markers.** The former crossings box is
  now an events timeline listing crossings and regime changes chronologically.
  Crossings are drawn as diamonds at the estimated value; regime changes as
  full-height guides; each marker's number links it to the list. The Graphs page no
  longer computes crossings in the browser: it consumes `/meteohub/events`, so the
  calculation is written once and shared with the analyses.
- **Analyse: blocks enriched with events.** "Tendance de température" and "Tendance
  barométrique" now state the last trend change ("changement de tendance vers
  HH:MM : baisse → hausse"); "Chaleur et humidex" states the last combined
  temperature/humidity regime change; "Comportement thermique du bâtiment" and
  "Modèle d'inertie intérieure" state the last Indoor/Outdoor temperature crossing
  (groundwork for thermal-inertia work).
- **Sticky Météo header and filters (both tabs).** The header and filter bar of the
  Météo pages (Graphs and Analyse) stay pinned while scrolling, so the filters are
  reachable anywhere on the page and changing one no longer jumps back to the top.

### Changed

- Crossings are now computed server-side (C++ `MeteoEvents`) instead of in the
  browser, gaining the crossing sense and a single shared implementation. The em
  dash of the original spec examples is replaced by "-" per the punctuation rule.

## [0.53.0] - 2026-09-15

### Added

- **Graphs: detection and display of series crossings.** When both Indoor and
  Outdoor of the same physical quantity are drawn, morfAnalytics now detects the
  instants where the two values become equal (temperature, humidity, pressure).
  - Detection works on `D(t) = Outdoor(t) - Indoor(t)`: a crossing is a sign
    change of `D`. Both series are projected onto a common clock by linear
    interpolation, never across a real sensor gap. The crossing time and value
    are themselves interpolated between the two enclosing measurements (an
    estimate, not an acquired sample).
  - A per-quantity dead band (eps) avoids spurious events from noise or curves
    that touch and immediately re-cross.
  - No crossing is ever produced between quantities of different natures
    (temperature vs humidity, etc.): the behaviour is limited to comparable
    series (same quantity, same unit).
  - On the plot each crossing is materialised by a vertical guide, a diamond
    marker at the estimated value and a number that links it to the list.
  - A "Croisements détectés" panel under the chart lists the events
    chronologically (time, quantity, estimated value, explicit wording), turning
    the plot into a first analytical timeline. Groundwork for the upcoming
    thermal-inertia work, whose first event of interest is exactly the moment the
    outdoor temperature catches up with the indoor one.

## [0.52.1] - 2026-09-14

### Documentation

- **Docs pass over the Meteo domain.** The web-interface guide now documents the
  Meteo tabs (Analyses and Graphs), FILESYSTEM lists the three work caches
  (indoor, outdoor, forecast), ARCHITECTURE describes the per-analysis context
  (IN / OUT / both) with no cross fallback, ROADMAP marks the IN/OUT split,
  forecast-vs-observed and Graphs as done, and the English docs index links the
  French guides that existed only in the tree. No behaviour change.

## [0.52.0] - 2026-09-14

### Added

- **Graphiques: value axes (left and right) and hover tooltip.**
  - Dynamic value scales on both sides of the plot. In "Toutes" each metric gets
    its own coloured axis (temperature left, humidity and pressure right), so the
    six curves are read against real values, not just normalised shapes.
  - Hovering the plot shows a guide line and a tooltip listing, at the pointed
    time, every curve's value with its unit and colour (a point beyond a real gap
    is not invented).

## [0.51.0] - 2026-09-14

### Changed

- **Graphiques: curves stay curves on every period, and "Toutes" is one chart.**
  - The line-break threshold is now per-series `max(2.5 x bucket, 20 min)`: a floor
    for short views (where the bucket is finer than the ~5 min cadence, which left
    6 h empty and 12 h dotted) and proportional to the bucket for long views (so
    30 j, where a point spans hours, still draws a continuous line). The line only
    breaks on a real sensor silence (gap well beyond the normal spacing).
  - "Toutes" now overlays the three metrics on a SINGLE chart (six curves with
    IN+OUT), each normalised to its own scale so shapes and timing are comparable;
    colour = metric, indoor drawn thinner and dimmed, real ranges in the legend.
  - The metric selector label is "Afficher" (it picks one metric or all), and
    single-metric Y-axis labels dropped the unit that was clipping (e.g. pressure).

## [0.50.0] - 2026-09-14

### Changed

- **Graphiques tab: continuous curves, distinct colours, all metrics.**
  - Measurements land every ~5 min: those spacings are no longer treated as holes.
    `seriesJson` emits only non-empty buckets (plus `bucket_s`), and the chart
    connects consecutive points, breaking the line only on a real silence (gap >
    ~2.5 buckets). No more dotted-looking broken curves.
  - IN + OUT now uses two distinct solid colours (outdoor blue, indoor orange)
    instead of a dashed line.
  - New "Toutes" metric option: temperature, humidity and pressure each get their
    own chart (their scales are unrelated), every chart keeping the same blue/orange
    IN/OUT convention - the readable way to show all six curves at once.

## [0.49.0] - 2026-09-14

### Added

- **New "Graphiques" tab (`/meteohub/graphs`).** Where analyses answer "what does
  it mean?", the graph answers "show me what actually happened": temperature (and
  humidity, pressure) over time, source Indoor / Outdoor / both on one time axis
  (outdoor solid, indoor dashed). Period presets 6 h to 30 j. Self-contained page
  (SVG drawn client-side, no CDN), fed by the new `GET /meteohub/series?ctx=&metric=&hours=`
  route which returns a sub-sampled series (bucket averages, gaps preserved) from
  the collected caches (`AnalyticsModule::seriesJson`). A tab bar links Analyses
  and Graphiques both ways. First visual entry point toward the analyses (e.g. the
  IN+OUT view makes the inertia lag and damping visible at a glance).

## [0.48.0] - 2026-09-14

### Added

- **Forecast-vs-observed analysis (`forecast_vs_observed`, weather chantier step 9,
  analytics side).** New `ForecastStore` (dedicated SQLite cache, upsert by target
  day) and `ForecastCollector` (pulls MeteoHub's `/api/forecast/history`), wired
  into the module: collected each maintenance cycle and on "Collecter et
  actualiser", purged by "Vider le cache", exposed under `collector_forecast` in
  `/status`. The analysis (context Out) compares, day by day, the archived
  day-ahead forecast against the observed OUT min/max, reporting bias and mean
  absolute error on T° min/max plus the latest evaluated day's detail. Analyses now
  receive `AnalysisContext::forecastStore`. No cross-context fallback.

## [0.47.0] - 2026-09-14

### Added

- **Indoor inertia model (`indoor_inertia_model`, relation / Both context)** - the
  predictive step of the weather chantier (step 10). Extends `thermal_behaviour`
  from measurement to a simple model: indoor temperature is fitted as a linear
  function of outdoor temperature shifted by the building's inertia lag,
  `T_in ≈ offset + gain × T_out(t - lag)`. Reports the lag, the gain (damping), the
  offset (own contribution: heating/occupancy/sun), the fit quality (R²/RMSE/MAE),
  and the model's predicted indoor temperature "now" versus the actual, with the
  residual. No cross-context fallback; each series keeps its provenance.

## [0.46.0] - 2026-09-14

### Changed

- **"Actualiser" button was misleading** - it only recomputed analyses on the
  already-collected cache and refreshed the status, never triggering a collection.
  Split into two honest buttons: **"Collecter et actualiser"** now triggers a real
  collection cycle from the device (new `collect_now` maintenance action calling
  the collectors' sync) then reloads, and **"Rafraîchir l'affichage"** does the
  former recompute-only refresh. Collection is asynchronous, so the page reloads
  again shortly after to show freshly landed measurements.

## [0.45.0] - 2026-09-14

### Fixed

- **"Purge cache" now clears both weather caches.** The `purge_all` maintenance
  action only purged the indoor store (`meteohub-cache.sqlite`), leaving the whole
  outdoor history (`meteohub-out-cache.sqlite`) in place. It now purges both IN
  and OUT stores (samples and collection cursors), so a clean restart really
  starts from zero and both flows re-collect from the device.
- **French row labels for the comfort and thermal analyses.** The `indoor_comfort`
  and `thermal_behaviour` cards showed their result rows with English labels (Dew
  Point, Mold Risk, Indoor Temp, ...) because those keys were missing from the UI
  `FIELD_LABELS` map and fell back to the raw key. Added French labels for every
  field of both analyses (plus a shared `ctx` -> "Contexte").

## [0.44.0] - 2026-09-14

### Added

- **Context selector in the analyses web UI.** A global "Contexte" dropdown
  (Auto / Extérieur / Intérieur / Les deux) forces the `ctx` of every analysis;
  "Auto" keeps each analysis on its intrinsic default. Each analysis card now
  shows a context badge (Extérieur / Intérieur / Int + Ext) so the provenance is
  visible at a glance.

## [0.43.0] - 2026-09-13

### Added

- **First comfort analysis (In context): "indoor_comfort"** (Confort intérieur).
  Reads the indoor cache and reports temperature and humidity comfort zones, dew
  point, absolute humidity, and a condensation/mould risk cue when indoor
  humidity is high. Defaults to IN (comfort describes the inside) and never falls
  back to outdoor measurements. New "confort" group.

## [0.42.0] - 2026-09-13

### Added

- **First relation analysis (Both context): "thermal_behaviour"** (Comportement
  thermique du bâtiment). Reads both caches (indoor + outdoor) and characterises
  how the building filters outdoor variations: the current indoor/outdoor gap,
  the damping (indoor amplitude / outdoor amplitude - the lower, the more the
  building buffers), and the lag in hours where indoor best follows outdoor
  (thermal inertia), via lagged Pearson correlation on hourly means. No
  cross-context fallback: each series keeps its provenance. New "relation" group.

## [0.41.0] - 2026-09-13

### Changed

- **Analyses are context-aware (IN / OUT / Both).** Each analysis declares an
  intrinsic default context (all current weather/climate analyses = OUT); it is
  overridable per call via `params["ctx"]` ("in"|"out"|"both") but never
  mandatory. `AnalysisContext` now carries both caches (`storeIn`/`storeOut`) and
  the resolved primary `store`; the catalog exposes each analysis's `ctx`.
- **No cross-context fallback.** A weather analysis (OUT) whose outdoor cache is
  empty now reports "données extérieures indisponibles" instead of silently
  computing on indoor data. This also fixes weather analyses previously running
  on the indoor stream. Run an analysis on the other context explicitly with
  `ctx` when relevant; relation models (Both) read `storeIn` + `storeOut`.

## [0.40.0] - 2026-09-13

### Added

- **Outdoor (OUT) weather ingestion.** The meteo module now collects the outdoor
  stream from MeteoHub alongside the indoor one, into a separate cache
  (`meteohub-out-cache.sqlite`). `MeteoHubCollector` gained a `ctx` parameter
  ("in" default, "out") propagated to `/api/history/days` and `/api/history/raw`
  (MeteoHub ≥ 1.17.0). Two caches, one per context, following the generic-store
  doctrine: IN = indoor comfort, OUT = outdoor weather. `/status` reports both
  collectors (`collector` and `collector_out`). Analyses still run on the indoor
  cache for now; pointing the weather analyses at OUT is the next step.

## [0.39.0] - 2026-09-07

### Added

- **Availability trend graphs and quarterly roll-up on the Machines page.** The
  Supervision section now draws two trend charts derived from the permanent daily
  aggregates - incidents per day and downtime (minutes) per day - so drift shows up
  at a glance, plus a **Trimestres** table (incidents, crashes, restarts, downtime,
  availability per quarter) from morfMonitor's new `GET /api/stats/quarterly`. The
  background read-through now also pulls the quarterly endpoint alongside events,
  daily and life.

## [0.39.1] - 2026-09-07

### Fixed

- **The HTTP server no longer blocks the event loop draining a reply to a slow client.**
  Same defect and fix as morfMonitor 0.21.1 / morfBeacon 0.7.1: `reply()` used a
  synchronous `waitForBytesWritten` drain that, while serving a large page or data
  response to a slow peer, starved the morfBeacon heartbeat timer on the same event
  loop (the service appearing to vanish from the parc while running). Replies now close
  asynchronously, with a 10 s dead-client guard.

## [0.38.0] - 2026-09-07

### Added

- **Supervision memory on the Machines page (`morfhistory/1` consumer).** The
  `/monitor` page now shows what morfMonitor 0.20+ remembers over time: an overall
  availability tile row (global availability, total incidents, cumulative downtime),
  a per-service table for the current day (incidents by cause crash/stuck/silent,
  downtime, availability), and a **24 h chronology** of structured events (crash,
  stuck, heartbeat lost/recovered, restarts, gaps) with severity-coloured badges.
  morfMonitor stays the **owner** of that memory; morfAnalytics only reads it. The
  `MonitorModule` fetches the three `morfhistory/1` endpoints (`/api/events`,
  `/api/stats/daily`, `/api/stats/life`) from each discovered morfMonitor in the
  background (read-through, throttled ~60 s, cached per machine) and serves the last
  known copy synchronously via `GET /monitor/history?machine=` - no blocking network
  call in the HTTP handler. A machine with no 0.20+ morfMonitor simply shows an
  explanatory note; forgetting a machine drops its cached history too.

## [0.37.0] - 2026-09-06

### Fixed

- **"attempt to write a readonly database" on every analytics collection.** All SQLite
  caches (meteo, monitor, github, sitewatch-history) were stored under `/opt` (via a
  shipped `cache_dir` default), which escapes systemd's `StateDirectory` ownership
  management. When the service's user changed (an old dedicated `morfanalytics` user →
  the invoking user), the existing files kept the old owner and became unwritable, so
  every collection failed - meteo stopped updating on Aug 27. State now lives under
  `/var/lib/morfsystem/morfanalytics` (the `StateDirectory` systemd creates and owns for
  the service user), the doctrine's place, so a user change can never orphan it again.

### Changed

- **All analytics state paths default to `/var/lib` (via `StateDirectory`), not `/opt`.**
  A shared `morfanalytics::stateDir()` (`$STATE_DIRECTORY`, else
  `/var/lib/morfsystem/morfanalytics`) is now the fallback for the meteo, monitor,
  github and sitewatch-history caches; the hardcoded `/opt/morfanalytics/cache`
  fallbacks are gone. The shipped config's `cache_dir`/`sitewatch_cache_dir` are emptied
  so they resolve to that state dir; an explicit path in config still overrides.
  Migrating an existing install: move `/opt/morfanalytics/cache/*.sqlite*` to
  `/var/lib/morfsystem/morfanalytics/` (owned by the service user) before deploying.

## [0.36.1] - 2026-09-03

### Changed

- Re-vendored morfDeploy 0.20.5 (opt-in arm64 cross-packaging and the sysroot
  `.shlibs` Depends resolution). The VERSION is bumped so the source tag matches
  the rebuilt artifact after this vendored-tooling update; without it the release
  provenance check rejects a package built past the previous tag.

## [0.36.0] - 2026-09-02

### Added

- **Photographic context on the /photo page** (contract `morfphoto-context/2`).
  `context` and `subject` become two independent categorical dimensions in the
  existing generic filter engine: filterable on their own, combinable with every
  technical dimension (camera, lens, focal, ISO…), and available in the matrix, the
  A/B comparison and saved views. `null` (unqualified) and `INCONNU` (a real value)
  stay distinct.
- A preset bar of ready-made analyses (filter shortcuts, never a rule baked into the
  data): "Focale naturelle" = `DECOUVERTE + GENERAL`, plus spontaneous vs prepared
  wildlife, events, shows, missions, to compare practices side by side.
- Multi-source merge (`fetchMerged`) now carries `context`/`subject` through the
  global dictionaries, so combined-machine analysis keeps the context. Single-source
  datasets already passed it through unchanged; a dataset without the columns still
  works (backward compatible).

## [0.35.0] - 2026-08-26

### Added

- Weather observations (human annotations), phase 1. Users can record what they
  actually saw - a thunderstorm, strong wind, hail, a clearing sky - tied to a
  time span, alongside the measurements the station records. The station only
  measures temperature, humidity and pressure; observations capture the rest.
  - Storage: a single JSON file in the service's persistent state
    (`$STATE_DIRECTORY/meteo-annotations.json`), kept separate from the
    reconstructible measurement cache and written atomically, so an observation
    survives a cache purge and is never left half-written.
  - HTTP API on the Meteo domain: `GET /meteohub/annotations` (list plus the
    suggested type vocabulary), `POST /meteohub/annotations` (create or update),
    `POST /meteohub/annotations/delete` (remove by id).
  - Web page `/meteohub`: an "Observations météo" section to create, edit and
    delete observations (start, end, one or more types, free-text description).
  - Time bounds are stored in Unix seconds, matching the measurement time axis,
    so a future observation-to-measurement lookup is a plain range query.
  - Covered by `test/annotations_test.cpp` (CRUD, validation, ordering,
    persistence across restart).
  - Documented in `docs/fr/OBSERVATIONS.md` (storage format, API, interface).

  Automatic episode detection is intentionally out of scope for this phase.

## [0.34.6] - 2026-08-24

### Ajouté

- `docs/fr/INTERFACE-WEB.md` : aperçu illustré des pages web (portail, analyse des
  machines, GitHub, photothèque), rendues depuis le vrai HTML/CSS des pages avec
  des données d'exemple anonymisées. Ajouté à l'index de la documentation.

## [0.34.5] - 2026-08-24

### Corrigé

- La page `/monitor` ne reste plus vide et figée « hors ligne » quand le
  navigateur a mémorisé une machine qui n'existe plus (clé de `localStorage`
  d'avant une réinstallation, ou machine oubliée). Le serveur retombe désormais
  sur une machine connue lorsque la clé demandée est inconnue, et la page adopte
  puis mémorise la machine réellement servie. La collecte, elle, n'était pas en
  cause : seule la sélection de machine bloquait l'affichage.

## [0.34.4] - 2026-08-21

### Modifié

- Resynchroniser la copie vendorée de morfdeploy vers 0.17.3.

## [0.34.3] - 2026-08-21

### Corrigé

- La durée d'une compilation sur `/monitor` suit le vrai ninja (premier
  compilateur jusqu'au lien), via morfDeploy 0.17.2. Un `cmake --build` déjà à
  jour n'invente plus 1 s. La fenêtre CPU/temp autour d'une activité courte
  n'est plus élargie à 90 s.

## [0.34.2] - 2026-08-21

### Corrigé

- Les compilations du domaine Monitor affichaient une durée nulle et pas de
  CPU/température max. `POST /api/monitor/activity` relit les horodatages même
  quand JSON les envoie comme entiers (Python `int(time.time())`) ; une fenêtre
  trop courte s'élargit pour croiser les relevés ; l'affichage montre aussi les
  secondes.

## [0.34.1] - 2026-08-21

### Corrigé

- Un même poste Photo n'apparaît plus deux fois (IP LAN + nom). L'affichage
  privilégie le nom d'hôte, l'IP n'est qu'un repli. Le lien PhotoHub
  (`?source=` en IP) se fusionne avec la source locale.

## [0.34.0] - 2026-08-21

### Ajouté

- Les boîtiers possédés (onglet Configuration de `/photo`) s'enregistrent dans
  l'état du service (`GET`/`POST /photo/practice`) : on les rappelle et on les
  modifie plus tard, sans dépendre du navigateur.
- L'onglet Configuration compare, par poste, les compteurs PhotoHub (liste,
  résumé) et l'export `dataset` lu par l'analyse.

### Corrigé

- Le timeout d'export photothèque passait à 8 s : l'instantané périodique
  comptait moins de photos que PhotoHub. L'export attend désormais 60 s.

## [0.33.1] - 2026-08-21

### Corrigé

- Si `/etc` n'a pas encore le module `github` (config non écrasée à l'upgrade),
  le service en crée un tout seul. POST `/github/ingest` n'est plus perdu en
  HTTP 405 à cause d'un chemin mal normalisé.

## [0.33.0] - 2026-08-21

### Corrigé

- La page GitHub affiche l'erreur d'ingestion au lieu d'un tableau de zéros.
  L'ingest SiteWatch recopie aussi la fenêtre 14 j, les pages, les référents et
  les assets. `QJsonValue::toDouble` reste le seul accès numérique JSON (Qt Pi).

### Ajouté

- Filtres `from` / `to` / dépôt / métrique, tris sur les tableaux, tuiles
  (jours connus, moyenne, jour le plus actif).

## [0.32.1] - 2026-08-21

### Corrigé

- Compilation Linux ARM64 : `QJsonValue` n'a pas `toLongLong` sur le Qt du Pi.
  L'ingestion SiteWatch relit count/uniques via `toDouble`, comme le reste du
  magasin GitHub.

## [0.32.0] - 2026-08-21

### Modifié

- Le domaine GitHub reçoit la vérité consolidée de SiteWatch
  (`POST /github/ingest`, contrat `sitewatch-github/1`). Il ne tire plus les
  objets bruts depuis morfCollector.

## [0.31.0] - 2026-08-20

### Ajouté

- **Domaine GitHub.** Module `github` : import idempotent des objets
  `github-traffic/1` depuis morfCollector (capacité `collection`), tables
  dédiées, upsert quotidien des vues/clones, snapshots glissants des pages et
  référents, deltas de téléchargements jamais négatifs. Page `/github` (vue
  globale et par dépôt). morfAnalytics n'interroge jamais GitHub.

## [0.30.0] - 2026-08-20

### Ajouté

- Mise à jour de la copie vendorée de morfDeploy 0.14.0 pour le packaging avec
  provenance vérifiée.

## [0.29.5] - 2026-08-18

### Ajouté

- **Déclaration de purge** dans `service.json` : catégorie `sitewatch-history`
  (les synthèses SiteWatch, `sitewatch-history.sqlite`), via `from_config`
  (`sitewatch_cache_dir`, type `dir`, repli `app/cache`) de morfDeploy 0.6.0.
  Effaçable par `morf purge morfAnalytics sitewatch-history` (dry-run, garde
  service actif, confirmation). Les historiques `monitor` et `meteo` NE sont PAS
  déclarés : leurs chemins viennent de params par-module imbriqués → ils
  relèveront d'un purge `command` (binaire), sous-chantier C++ à faire et vérifier
  sur le Pi. Aucun changement de code du service.

## [0.29.4] - 2026-08-18

### Corrigé

- **Compilation cassée sous un Qt 6 plus ancien** (Linux Mint) : le correctif
  d'avertissement de `0.29.3` employait `QTimeZone::UTC`, qui n'existe qu'à partir
  de **Qt 6.5** (`'UTC' is not a member of 'QTimeZone'`). `MeteoSyncPublisher`
  choisit désormais l'API selon la version via un garde `QT_VERSION` :
  `QTimeZone::UTC` sur Qt ≥ 6.5 (sans avertissement), `Qt::UTC` sur Qt < 6.5 (où
  cette surcharge n'est pas encore dépréciée). Compile proprement des deux côtés.

## [0.29.3] - 2026-08-17

### Corrigé

- **Avertissement de compilation supprimé** (Qt 6) : la surcharge `Qt::UTC` de
  `QDateTime::fromSecsSinceEpoch` est dépréciée ; remplacée par `QTimeZone::UTC`. Aucun
  changement de comportement, mais une compilation propre - un warning peut faire douter.

## [0.29.2] - 2026-08-17

### Corrigé

- **Les sections ne se referment plus toute seules.** Modifier un croisement dans
  **Analyses croisées** ou cliquer un réglage (focales, ISO...) rendait de nouveau la
  page et refermait la section qu'on était en train de consulter : il fallait recliquer
  sur la flèche pour la rouvrir. L'état déplié/replié de chaque section est désormais
  conservé d'un rendu à l'autre.

### Modifié

- **Analyses croisées** passe avant **Dossiers** dans l'ordre des sections.
- Derniers tirets cadratin de la page remplacés par le tiret simple.

## [0.29.1] - 2026-08-17

### Modifié

- **Exploration réorganisée en sections repliables**, pour une lecture progressive (la
  page devenait longue et dense). L'essentiel est ouvert d'emblée - **Vue d'ensemble**,
  **Quand** (années/mois), **Avec quoi** (matériel) - et l'avancé est replié :
  **Réglages** (focales, ISO, ouvertures, vitesses, type), **Dossiers**, **Analyses
  croisées** (matrice, comparaisons). Un non-initié voit d'abord l'essentiel et déplie le
  reste à la demande.

## [0.29.0] - 2026-08-17

### Ajouté

- **Onglets Exploration / Configuration** sur `/photo`. Le réglage rarement touché du
  matériel quitte la page d'analyse : l'exploration reste lisible, la configuration a sa
  place à part.
- **Filtre « Boîtiers possédés » (liste blanche).** Changement d'approche : au lieu
  d'exclure les boîtiers qu'on n'a pas, on **choisit explicitement son matériel** dans
  l'onglet Configuration, depuis la liste proposée par l'indexation. Aucune coche = tous
  les boîtiers ; sinon seules ces photos comptent (smartphone, boîtier emprunté, photos
  d'autres photographes… écartés ; les photos sans boîtier identifié passent toujours).
  Mémorisé et **enregistré dans les vues**.
- La liste des boîtiers est une **vraie liste de cases à cocher défilable** (deux
  colonnes), plus le `<select multiple>` qui « remontait » à chaque clic : cocher une case
  ne re-rend plus le panneau, le défilement reste en place.

### Modifié

- Le résumé de périmètre (onglet Exploration) affiche « N boîtiers possédés sur M » avec
  un lien direct vers Configuration. Le ∅ d'exclusion par barre est retiré (remplacé par
  le choix explicite du matériel).

## [0.28.2] - 2026-08-17

### Corrigé

- **Dédoublonnage qui amputait par excès.** Le dédup s'appliquait AUSSI à l'intérieur
  d'une même source, alors que morfPhoto garantit déjà des chemins uniques par poste :
  sur une base sans EXIF (dates nulles), des fichiers **distincts** partageant nom+taille
  se voyaient supprimés. Symptôme : « 15720 doublons écartés » sur une seule source.
  Le dédup est désormais **strictement inter-postes** (une empreinte revue depuis un
  AUTRE poste seulement est un doublon). Vérifié en réel : pi4fred seul → 15720 photos,
  **0 doublon**.
- **Postes en double dans la liste.** Le morfPhoto local apparaissait deux fois
  (`127.0.0.1` en config ET son nom via le beacon sur l'IP du LAN), et une machine
  multi-domiciliée autant de fois que d'interfaces. La liste est **dédoublonnée par
  machine** (une entrée, une URL - loopback préféré pour la locale). Le poste local est
  étiqueté **« <nom> (local) »** (ou « base locale ») au lieu de `127.0.0.1`.
- **Rafraîchissement aléatoire au changement de postes.** Cocher/décocher vite lançait
  des requêtes dont les réponses revenaient dans le désordre. Un garde de séquence ne rend
  plus que la réponse de la **dernière** requête émise.

## [0.28.1] - 2026-08-17

### Ajouté

- **Éditeur d'exclusion de boîtiers** sur `/photo` : une liste multi-sélection de tous
  les boîtiers présents (sélectionnés = exclus des stats), plus rapide que le ∅ des
  barres pour retirer d'un coup smartphones et boîtiers jamais possédés. Persisté comme
  périmètre courant et **enregistré dans les vues** (appliquer une vue réapplique ses
  exclusions).

### Modifié

- **Postes affichés par leur nom, plus par leur IP.** La ligne « Postes analysés » et les
  préfixes de dossiers fusionnés utilisent désormais le **hostname** annoncé par le
  beacon (pi4fred, macbooklinux…) plutôt que l'adresse IP, moins lisible. Repli sur
  l'hôte de l'URL si le nom n'est pas connu.

## [0.28.0] - 2026-08-17

### Ajouté

- **Analyse Photo MULTI-SOURCES.** La page `/photo` découvre les morfPhoto du parc par
  beacon (capacité `photo_index`, jamais par nom) et propose leurs postes en **cases à
  cocher** (pi4fred, pi4dev, macbooklinux, Windows…). On inclut **1, 2, 3+ postes** dans
  l'analyse ; changer la sélection **recharge en temps réel**, tous les filtres
  d'exploration restant présents. Les postes déclarés en config restent un filet ; le
  poste passé par PhotoHub (`?source=`) est pré-coché. Nouveau bloc `photo.discovery`
  (`enabled`, `udp_port`), endpoints `GET /photo/sources` et `GET /photo/data?sources=`.
- **Dédoublonnage inter-postes.** À la fusion, une photo indexée sur plusieurs postes
  (même CD gravé, dossier partagé) n'est **comptée qu'une fois**, via l'empreinte
  `fingerprint` du dataset (morfPhoto ≥ 0.7.0). Le nombre de doublons écartés et les
  postes injoignables sont affichés sous le sélecteur. Dictionnaires unifiés et dossiers
  préfixés du poste (« hôte · dossier ») pour ne jamais mélanger deux postes.
- **Vues de filtres enregistrées.** Mémoriser un jeu de filtres nommé et le réappliquer
  d'un clic (ex. « ma pratique réelle » qui exclut smartphones et boîtiers jamais
  possédés). Enregistrées **par valeur** (libellés, pas index) : une vue survit au
  changement de postes analysés. Enregistrer / appliquer / supprimer, persistées dans le
  navigateur.

## [0.27.0] - 2026-08-17

### Ajouté

- **Découverte automatique des morfMonitor par beacon.** Le domaine Monitor écoute
  désormais le beacon du parc et intègre seul tout morfMonitor qui s'annonce (capacité
  `system_monitor`, jamais par nom, morfMonitor ≥ 0.10.0). Une nouvelle machine est
  historisée sans aucune déclaration manuelle, exactement comme morfMonitor apprend les
  machines. Les sources déclarées en configuration restent un filet (machines sans
  beacon, périmètre figé) : les deux ensembles fusionnent. Nouveau bloc de config
  `monitor.discovery` (`enabled`, `udp_port`).
- **Oubli d'une machine (« Oublier cette machine »).** Suppression **définitive** d'une
  machine et de tout son historique (relevés machine et service, activités), par la page
  `/monitor` ou `POST /api/monitor/forget`. Geste explicite, réservé à une machine
  **déconnectée** (le bouton est inactif tant qu'elle est en ligne, sinon elle serait
  réintégrée aussitôt). Les données sont sinon **conservées** indéfiniment, machine
  connectée ou non.
- **`/status` du module monitor** expose l'état de découverte (`discovery` : écoute
  active, port, morfMonitor appris) en plus des sources déclarées.

## [0.26.3] - 2026-08-16

### Retiré

- **`scripts/linux/deploy-config.sh` supprimé, redondant.** Le déploiement de config
  est centralisé dans morfdeploy (`service.py config push --force`, ou `morf config
  deploy morfAnalytics`) : même effet (remplace la config déployée depuis le dépôt,
  sauvegarde horodatée, redémarrage), mais **multi-plateforme** (Linux et Windows) et
  sans script bash par projet. README (FR + EN) repointés. (Le script avait été ajouté
  en 0.26.2 ; l'équivalent centralisé existait déjà dans morfdeploy.)

## [0.26.2] - 2026-08-16

### Ajouté

- **Script `scripts/linux/deploy-config.sh`** (il manquait, comme pour morfPhoto). Il
  copie `config/morfanalytics.json` (ou l'exemple à défaut) vers
  `/etc/morfsystem/morfanalytics/morfanalytics.json`, en **sauvegardant** l'ancien
  fichier (`.bak-<date>`) et en **affichant le diff**, puis redémarre le service.
  Contrairement à `service.py update` (qui n'ajoute que les clés manquantes), il
  **remplace** la config déployée - la bonne commande après avoir changé une source
  (module `monitor`, `photo`, `analytics`). Options `--no-restart`, `--if-absent`,
  `--help` ; testable sans root via `MORF_SUDO`/`MORF_CONFIG_DIR`.

## [0.26.1] - 2026-08-16

### Corrigé

- **Monitor : slash de fin toléré dans une source.** `http://pi4fred:8790/` construisait
  `…8790//api/all` ; les slashes terminaux sont désormais retirés avant d'ajouter le
  chemin. La config d'exemple et réelle historise pi4fred et pi4dev par défaut.

## [0.26.0] - 2026-08-16

### Ajouté

- **Monitor - activités & compilations.** Le domaine gagne un modèle d'activité
  générique et la vue Builds, le cas d'usage central de la spec.
  - **Endpoint d'ingestion** `POST /api/monitor/activity` : un composant qui connaît
    son activité (compilation, indexation…) la signale ; elle est historisée dans une
    table `activity` **indépendante des samples** (elle survit à la purge du brut). On
    ne devine jamais une activité d'un pic CPU.
  - **Vue Builds** sur `/monitor` : compilations par projet (nombre, réussites/échecs,
    temps total, durée moyenne/min/max - sur les builds réussis pour ne pas fausser la
    moyenne), et liste des dernières activités avec le **coût système** mesuré sur la
    fenêtre exacte de chacune (`MonitorStore::windowStats`).
  - Correctif : les builds/activités sont renvoyés même quand aucune machine n'est
    encore historisée (ils ne dépendent pas des samples).

## [0.25.0] - 2026-08-15

### Ajouté

- **Monitor - vue « qui consomme quoi » (par service).** La page `/monitor` gagne une
  section Services : classement des services par CPU et par mémoire (moyenne sur la
  période) en barres, et tableau détaillé (CPU moy/max, RAM moy/max, nombre de relevés)
  par service. Les relevés par service étaient déjà collectés depuis 0.24.0 ; ils sont
  maintenant agrégés (`MonitorStore::serviceStats`) et exposés dans `/monitor/data`.
  C'est la partie que la spec appelle essentielle : passer de « la machine travaille » à
  « ce service coûte tant ».
- **Rétention des relevés bruts** (`retention_days`, défaut 90 ; `0` = illimité). Le
  module purge une fois par jour les relevés machine et service antérieurs à l'horizon,
  pour borner la base sur une machine modeste. Étape simple avant la compaction par
  paliers (rollups + mémoire remarquable) prévue ensuite. Exposée dans `/modules`.

## [0.24.0] - 2026-08-15

### Ajouté

- **Domaine Monitor - page `/monitor` (premier incrément).** morfAnalytics historise
  désormais les métriques des machines du parc remontées par morfMonitor et les
  représente dans le temps ; c'est le point où morfSystem acquiert une mémoire de son
  propre fonctionnement.
  - **Module `monitor`** : interroge périodiquement un ou plusieurs morfMonitor
    (`/api/all`), extrait métriques machine et par service, et les écrit dans un
    historique SQLite local. Frontière tenue : morfMonitor reste la sonde, ce module
    ne fait qu'échantillonner, stocker et représenter.
  - **`MonitorStore`** : schéma **hybride** (table large `sample_machine` +
    `sample_service`), déjà taillé pour les rollups/rétention/purge à venir. **NULL
    préservés** : une valeur absente n'est jamais un 0 (température sous Windows, source
    hors ligne…).
  - **Sous-échantillonnage côté serveur** : la série renvoyée par `/monitor/data` suit
    la période demandée (~300 points), jamais le brut ; les trous restent des trous.
  - **Page `/monitor`** : vue d'ensemble (CPU, RAM, température, charge, stockage,
    services actifs, uptime) + séries temporelles CPU / RAM / température / charge, avec
    sélecteur de machine et de période (1 h → 30 j), filtres persistants (localStorage),
    badge de version. Lien ajouté au portail. Configurée via le module `monitor`
    (`sources`, `interval_ms`, `db_path`).
  - Détail par service, activités (compilations…), baseline et anomalies : incréments
    suivants.

## [0.23.3] - 2026-08-14

### Modifié

- **Titre de la page MeteoHub conforme aux pages sœurs.** Le `<h1>` affichait
  « morfAnalytics » ; il devient **« Analyse de la météo »**, dans la même famille
  que « Analyse de la photothèque » et « Analyse des sites ». Le `<title>` d'onglet
  passe à « morfAnalytics - Météo » (aligné sur « morfAnalytics - Photo »).
- Tiret cadratin résiduel corrigé dans le `<title>` de la page SiteWatch
  (« - » -> « - »), conforme à la constitution.

## [0.23.2] - 2026-08-14

### Ajouté

- **Badge de version sur les pages Photo et SiteWatch**, comme sur la page MeteoHub.
  La page `/photo` lit `/status` côté navigateur et affiche `v<version>` à côté du
  titre ; la page `/sitewatch` (rendue côté serveur, sans JS) reçoit la version
  injectée directement via `morfanalytics::version()`. Les trois pages exposent
  désormais la version du service de façon cohérente.

## [0.23.1] - 2026-08-14

### Corrigé

- Resynchronisation de la copie vendorée de **morfBeacon**
  (`third_party/morf/beacon`) en 0.6.1, qui corrige la troncature des grandes réponses
  `/status` dans `StatusServer` (fermeture sans drainage du tampon d'écriture). Même
  classe de bug que le correctif déjà appliqué au `HttpServer` de morfAnalytics pour la
  page `/photo`. On attend désormais que `bytesToWrite()` retombe à zéro avant de fermer.

## [0.23.0] - 2026-08-14

### Ajouté

- **Moteur de filtres unifié et croisements analytiques.** La page Photo devient un
  vrai outil pour poser des questions au corpus, pas seulement réduire l'affichage.
  - **Nouvelles dimensions filtrables** : type de fichier, dossiers (libellés exposés
    par morfPhoto ≥ 0.5.1) et **période libre** (fenêtre d'années de … à …), qui
    s'ajoutent aux boîtiers, objectifs, années, mois, focales, ouvertures, ISO,
    vitesses. Toutes combinables (OR interne, AND entre dimensions), toutes cliquables
    depuis leur graphique.
  - **Filtres actifs restructurés** : le **périmètre de pratique** (boîtiers exclus,
    persistant) est affiché à part ; les **filtres analytiques** sont groupés par
    dimension, chaque valeur retirable individuellement ; « réinitialiser les filtres »
    n'efface plus le périmètre.
  - **Matrice analytique** : croisement libre Lignes × Colonnes (deux dimensions au
    choix) avec une mesure (nombre de photos, focale/ouverture/ISO/vitesse médiane).
    Répond à « quelles focales avec quel boîtier ? », « quels ISO par année ? »… sans
    multiplier les graphiques figés.
  - **Comparaison de groupes de filtres** : capturer le sous-ensemble courant comme
    Groupe A, puis un autre comme Groupe B, et comparer (photos, médianes, top focales,
    objectifs les plus utilisés). Plus puissant qu'un simple « boîtier A contre B ».
  - **Correctif serveur** : `reply()` vidait mal son tampon d'écriture ; les réponses
    dépassant ~20 Ko (la page Photo enrichie) étaient tronquées. Le corps est désormais
    entièrement drainé avant fermeture.

## [0.22.0] - 2026-08-14

### Ajouté

- **Filtres multi-critères** sur la page Photo. Chaque dimension accepte désormais
  PLUSIEURS valeurs : plusieurs boîtiers, plusieurs objectifs, plusieurs plages de
  focales, d'ISO, d'ouvertures, de vitesses, plusieurs années/mois. La logique est
  **OR à l'intérieur d'une dimension** (une photo passe si elle correspond à au moins
  un critère de cette dimension) et **AND entre dimensions**. Un clic ajoute un
  critère, un reclic le retire ; chaque valeur active a son propre chip, retirable
  individuellement, et « tout réinitialiser » les efface tous. Exemple : deux boîtiers
  + deux plages ISO restreint aux photos de l'un OU l'autre boîtier, à l'une OU l'autre
  sensibilité.

## [0.21.0] - 2026-08-14

### Ajouté

- **Analyses approfondies** sur la page Photo (Phase 2) :
  - **Tendances (médianes)** de focale, ouverture, ISO et vitesse, avec le nombre de
    valeurs connues.
  - **Focales - détail** : focales exactes (au mm) les plus fréquentes, qui révèlent
    les positions réellement utilisées d'un zoom sans les présupposer.
  - **Vitesses d'obturation** : distribution par plages, filtrable et croisable comme
    les autres dimensions.
  - **Boîtiers - chronologie** : années d'usage et période (première → dernière photo)
    par boîtier ; fait apparaître naturellement les changements de matériel.
  - **Objectifs** : boîtiers associés listés quand un objectif est filtré.
- **Comparaison de deux sous-ensembles** (par année, boîtier ou objectif) : colonnes
  A/B côte à côte (photos, médianes focale/ouverture/ISO/vitesse, top focales) pour
  visualiser des différences de pratique, dans le périmètre filtré courant.
- **Périmètre de pratique côté service** (`exclude_cameras`) : des boîtiers peuvent être
  exclus par défaut des analyses (matériel emprunté, fichiers importés d'autrui). La
  page fusionne ces exclusions de politique avec celles choisies dans le navigateur.
  Corpus ≠ pratique : la présence d'un fichier n'implique ni appartenance ni usage.
- **Passage de contexte depuis PhotoHub** : `GET /photo?source=<baseUrl morfPhoto>`
  ouvre les analyses de CETTE photothèque. Nouveau comportement de `GET /photo/data` :
  si `?source=` est fourni, morfAnalytics rapatrie cette instance à la demande (fetch
  synchrone borné) au lieu de sa source périodique configurée.

## [0.20.0] - 2026-08-14

### Ajouté

- **Page Photo transformée en interface d'exploration.** Jusqu'ici la page `/photo`
  n'affichait que quelques compteurs statiques rendus côté serveur. Elle devient une
  véritable exploration de la pratique photographique : on part d'une vue générale
  puis on descend dans les données via un **système de filtres croisés unique** qui
  pilote toute la page (année, mois, boîtier, objectif, focale, ISO, ouverture,
  combinables ; les graphiques eux-mêmes servent de filtres). Le calcul se fait
  désormais **côté navigateur**, sans dépendance externe.
- **Principe corpus ≠ pratique.** La présence d'un fichier n'implique ni appartenance
  ni usage personnel. Les boîtiers peuvent être **inclus ou exclus** pour délimiter le
  périmètre réel de sa pratique ; les exclusions sont **mémorisées localement**
  (localStorage). Exclure un boîtier est une interprétation : elle vit dans
  morfAnalytics, jamais dans morfPhoto (souverain).
- **Qualité des métadonnées rendue visible.** Chaque statistique affiche son
  dénominateur (« calculé sur 18 000 / 23 000 photos »), sans donner de précision
  artificielle à des données partielles.
- **Pull du nouvel export compact de morfPhoto** (`GET /api/v1/photos/dataset`,
  morfPhoto ≥ 0.5.0) : morfAnalytics rapatrie le jeu de données colonnaire et fait
  toute l'agrégation. Nouveau point d'entrée **`GET /photo/data`** (JSON) que la page
  récupère ; les données restent séparées de la présentation.

### Note

- Phase 1 du chantier « morfAnalytics Photo ». À venir : approfondissements par
  boîtier/objectif (timelines, focales réelles d'un zoom), vitesses d'obturation,
  comparaison de deux sous-ensembles, et passage de contexte depuis PhotoHub.

## [0.19.6] - 2026-08-14

### Corrigé

- README (FR/EN) : lien de la vue d'ensemble repointé vers
  `../morfSystem/docs/ARCHITECTURE.md`. L'ancien `MORFSYSTEM_ARCHITECTURE.md`
  (racine du parc) a été déplacé dans le dépôt morfSystem ; la référence était
  devenue un lien mort.

## [0.19.5] - 2026-08-14

### Documentation

- **README (FR/EN) : spécialisation Photo documentée.** L'espace `/photo`
  consommant **morfPhoto** (boîtiers, objectifs, focales regroupées, années) et
  son module de configuration `photo` (`source_url`) étaient absents des README
  depuis leur ajout en 0.19.0. FR : nouvelle entrée dans « Espaces Web » + liste
  des pages complétée ; EN : section « Photo library (morfPhoto) ».

## [0.19.4] - 2026-08-14

### Modifié

- **`config/morfanalytics.example.json`** : le `source_url` du module `photo`
  vaut désormais `http://127.0.0.1:8793` par défaut (morfPhoto sur la même
  machine, cas courant du parc) au lieu d'une chaîne vide. Une installation neuve
  affiche donc la page `/photo` sans étape de configuration manuelle ; mettre une
  autre IP si morfPhoto tourne ailleurs, ou vider pour désactiver la
  spécialisation Photo. Les configs déjà déployées dans `/etc` ne sont pas
  touchées (à ajuster à la main).

## [0.19.3] - 2026-08-14

### Corrigé

- Description de l'unité systemd : remplacement du tiret cadratin par un tiret
  simple, conformément à la règle de ponctuation du parc.

## [0.19.2] - 2026-08-14

### Modifié

- Resynchronisation de la copie vendorée de **morfBeacon**
  (`third_party/morf/beacon`) en 0.6.0, alignée sur le dépôt source
  (`IMetricsProvider.h`, `StatusServer.cpp`). Aucun changement de comportement.
- Ajout du marqueur de version manquant à la copie vendorée de **morfdeploy**
  (`third_party/morf/morfdeploy/VERSION` = 0.1.0) ; le code Python était déjà à
  jour. `morf doctor` de nouveau vert sur les copies vendorées.

## [0.19.1] - 2026-08-11

### Ajouté

- **Capacité morfBeacon `photo_analytics`** (ajout additif à `advanced_analysis`).
  Permet à PhotoHub de découvrir morfAnalytics par capacité et de proposer un lien
  vers la page `/photo`. Aucune dépendance forte : simple enrichissement optionnel.

## [0.19.0] - 2026-08-11

### Ajouté

- **Spécialisation Photo** : nouvelle page `/photo` et module `photo`. morfAnalytics
  lit les agrégats de morfPhoto (source de vérité de la photothèque) via son API
  `/api/v1`, n'émet que des GET, ne touche jamais au disque ni à sa base. Modèle
  « pull » comme la collecte Meteo : rafraîchissement périodique vers un instantané
  en mémoire, lu par la page sans bloquer le serveur.
- **L'interprétation vit ici** : regroupement des focales BRUTES en focales usuelles
  (`focal_buckets` configurable, jeu par défaut fourni), les valeurs brutes restant
  souveraines dans morfPhoto. La page affiche photos présentes, boîtiers, objectifs,
  répartition par année et focales regroupées.
- Entrée « Analyses Photo » ajoutée au portail racine ; type de module `photo` dans
  la fabrique ; configuration d'exemple (`source_url`, `refresh_ms`, `focal_buckets`).

## [0.18.2] - 2026-08-11

### Corrigé

- **L'interface web annoncée pointait sur `/meteohub` au lieu du portail racine.**
  morfAnalytics est un service multi-domaines (Meteo, SiteWatch, Photo à venir) ;
  son `web_ui` doit désigner la racine `/` qui liste les spécialisations, pas l'une
  d'elles. Un consommateur comme morfMonitor liait donc vers `:8799/meteohub` au
  lieu de `:8799`. Corrigé dans le point unique `fillAnnouncedDetail`
  (`SelfDescription.h`) : `webUiPath = "/"`.
- **Badge de version des README réaligné sur `VERSION`** (0.18.2) : il était resté
  à 0.17.0. `morf doctor` vérifie cette cohérence.

## [0.18.1] - 2026-08-01

### Fixed

- Les sources des pages compilées sont déplacées de `src/web/` vers `src/pages/`
  afin de ne plus être concernées par la règle historique d'exclusion `web/`
  lors des déploiements. La compilation distante retrouve ainsi tous les fichiers.

## [0.18.0] - 2026-08-01

### Changed

- Fondation du rendu Web modulaire : le portail, MeteoHub et SiteWatch possèdent
  désormais chacun leur unité de page compilée sous `src/web/`. `HttpServer` se
  limite progressivement au routage et à la fourniture des données.
- Cette structure est extensible : une future source, telle que GatewayLab,
  pourra ajouter sa page sans modifier les espaces existants.

## [0.17.0] - 2026-08-01

### Ajouté

- **Analyses SiteWatch approfondies.** morfAnalytics compare les synthèses
  successives d'un site, détecte les variations inhabituelles de trafic, les
  pics quotidiens, les nouveaux robots, la répétition des tentatives sensibles
  et l'évolution du taux d'erreurs HTTP.
- Une barre d'apprentissage indique clairement lorsqu'une seconde synthèse est
  encore nécessaire pour établir les comparaisons dans le temps.

## [0.16.0] - 2026-07-31

### Changed

- **Page SiteWatch rendue côté serveur.** `/sitewatch` lit maintenant les
  synthèses dans SQLite et produit directement le HTML des cartes. Elle ne
  dépend plus de JavaScript ni d'un appel asynchrone du navigateur.
- La page se recharge automatiquement toutes les 30 secondes pour intégrer les
  nouvelles synthèses sans intervention.

### Verified

- Test de bout en bout : publication SiteWatch, écriture SQLite puis rendu de
  l'URL, des compteurs et des pages sensibles dans `/sitewatch`.

## [0.15.2] - 2026-07-31

### Fixed

- Correction d'une erreur de syntaxe JavaScript dans la page `/sitewatch` qui
  empêchait entièrement son chargement et laissait « En attente de données »
  affiché, même lorsque SQLite contenait des synthèses valides.
- Le script de la page est désormais contrôlé syntaxiquement lors de la
  vérification locale du service.

## [0.15.1] - 2026-07-31

### Fixed

- `/sitewatch/reports` relit désormais directement SQLite à chaque demande. Les
  synthèses restent ainsi affichées après le redémarrage de morfAnalytics.
- Le rendu Web utilise une référence DOM explicite, ce qui évite le conflit avec
  la propriété navigateur `content` qui laissait la page sur son message d'attente.

## [0.15.0] - 2026-07-31

### Ajouté

- **Historique SiteWatch SQLite.** Chaque synthèse reçue est désormais ajoutée à
  `/opt/morfanalytics/cache/sitewatch-history.sqlite`, ce qui permet de bâtir des
  analyses sur une période étendue. Seules les synthèses calculées sont stockées :
  les journaux d'accès demeurent souverains dans SiteWatch.
- Migration automatique de la dernière synthèse autrefois conservée dans
  QSettings, sans perdre l'état déjà reçu.

## [0.14.3] - 2026-07-31

### Fixed

- La limite de réception des rapports SiteWatch est portée à 1 Mio. Les rapports
  enrichis d'une version déjà installée de SiteWatch ne sont donc plus rejetés
  lorsque leurs listes de pages ou de robots sont importantes.

### Ajouté

- L'espace SiteWatch signale les journées de pic d'erreurs 404, de robots et de
  tentatives sensibles, en complément des classements principaux.

## [0.14.2] - 2026-07-31

### Fixed

- La page `/sitewatch` actualise désormais automatiquement les synthèses reçues.
  Elle ne reste plus bloquée sur « En attente de données » lorsque SiteWatch
  publie son rapport juste après l'ouverture de la page.

### Ajouté

- Les synthèses SiteWatch mettent en évidence le taux d'erreurs HTTP, les pages
  les plus consultées ou touchées, ainsi que les robots les plus actifs.

## [0.14.1] - 2026-07-31

### Fixed

- Réception SiteWatch compatible avec la publication JSON explicite de
  SiteWatch 1.11.1.

## [0.14.0] - 2026-07-31

### Modifié

- **Intégration SiteWatch finalisée.** SiteWatch découvre morfAnalytics sur le
  réseau, lui transmet automatiquement sa synthèse après chaque analyse et
  ouvre sa page dédiée. Le portail liste les deux espaces disponibles et la
  date de la dernière synthèse SiteWatch reçue.

## [0.13.0] - 2026-07-31

### Ajouté

- **Espace SiteWatch.** La page `/sitewatch` reçoit les synthèses publiées par
  SiteWatch et présente, par site, les requêtes analysées, erreurs HTTP, robots,
  tentatives sensibles et une conclusion lisible. Les synthèses sont conservées
  localement après le redémarrage du service.

### Modifié

- **Entrées Web séparées.** La météo est désormais accessible par `/meteohub` ;
  la racine présente les analyses disponibles. L'annonce réseau dirige MeteoHub
  directement vers son espace dédié.

## [0.12.0] - 2026-07-31

### Modifié

- **Page d'analyse réorganisée pour la lecture.** Elle présente désormais la
  situation actuelle, les conditions locales, l'historique et les repères, puis
  les analyses approfondies. Les informations de service et les outils de
  maintenance n'interrompent plus la consultation météo ; ils restent
  accessibles dans leurs sections repliées. Les cartes sont disposées par rangées
  cohérentes afin d'éviter les vides qui rendaient la page difficile à parcourir.
- **Analyses avancées rendues lisibles.** Les noms internes de l'API ne sont plus
  présentés comme des libellés utilisateur ; les seuils et détails de diagnostic
  sont expliqués et repliables. Les relevés atypiques sont résumés plutôt que
  présentés minute par minute.
- **Cycle journalier moyen gradué.** La courbe affiche maintenant sa température
  minimale, sa température maximale et les heures 0 h, 12 h et 23 h ; sa forme
  peut ainsi être interprétée directement.

## [0.11.0] - 2026-07-29

### Ajouté

- **Décomposition tendance / saison (`decomposition`)**, qui achève la vague 3.
  Décompose un canal en **tendance** (moyenne mobile centrée sur 24 h),
  **composante saisonnière** journalière (profil horaire moyen, centré) et
  **résidu**. Sortie synthétique : pente de tendance par jour, amplitude
  saisonnière et profil 24 h, écart-type du résidu, et **force** de la tendance et
  de la saison (diagnostics à la STL, `1 - Var(résidu)/Var(composante+résidu)`).
  Distincte de `daily_cycle` : elle isole la tendance de fond du cycle journalier.
  Couverte par `test/analyses_test.cpp`.

## [0.10.0] - 2026-07-29

### Ajouté

- **Vague 3 d'analyses (avancées).** Trois nouvelles analyses enfichables, groupe
  `avancé`, toutes à sortie synthétique :
  - **`anomalies`** : détection par **z-score robuste (MAD)**, insensible aux
    valeurs aberrantes qu'elle cherche justement (médiane + écart absolu médian,
    score d'Iglewicz-Hoaglin). Ne signale que les points les plus extrêmes,
    plafonnés, avec médiane/MAD/comptage.
  - **`correlations`** : corrélations à **décalage temporel** entre grandeurs
    (sur grille horaire), pour repérer qu'une grandeur en **précède** une autre ;
    renvoie le décalage qui maximise la corrélation par paire.
  - **`episodes`** : **segmentation d'épisodes** (canicule, coup de froid) -
    suites de jours consécutifs au-delà d'un seuil, avec durée et valeur extrême.
  - Couvertes par `test/analyses_test.cpp` (données synthétiques à propriétés
    connues : pics injectés, temp/hum anticorrélées, canicule prolongée).

## [0.9.1] - 2026-07-29

### Ajouté

- **Tests unitaires des formules météo (`MeteoMath`).** `MeteoMath` est la seule
  partie du moteur où une erreur est silencieuse (un résultat faux reste
  plausible) : `test/meteomath_test.cpp` vérifie point de rosée, humidité absolue,
  humidex, déficit de pression de vapeur et pression réduite au niveau de la mer
  contre des **valeurs de référence** issues de tables météorologiques, plus des
  **invariants** robustes (saturation, monotonie, altitude nulle, seuil humidex).
  Désactivés par défaut ; activer avec `-DMA_BUILD_TESTS=ON` puis `ctest`. Les 16
  vérifications passent (l'implémentation colle aux références à moins de 0,1
  d'écart typique).

## [0.9.0] - 2026-07-29

### Ajouté

- **Publication des synthèses journalières vers morfSync.** Les résultats
  d'analyse n'étaient jusqu'ici consultables que sur ce service. morfAnalytics
  publie désormais **une synthèse par jour** (min/max/moyenne + première/dernière
  valeur par canal) dans le journal morfSync `meteohub`, ce qui les rend lisibles
  par le reste du parc (morfDashboard, SiteWatch...). Écriture SEULE, à sens
  unique : jamais vers l'appareil (la source reste souveraine), morfSync n'est
  qu'un aval. Un jour = un enregistrement d'identité stable (`meteohub-<AAAAMMJJ>`)
  dont la révision est le nombre d'échantillons du jour : elle croît quand la
  journée se remplit, ce qui rend la publication naturellement **idempotente** (un
  jour inchangé n'est pas republié, et le hub reconnaît un `(id, rev)` déjà vu).
  La série temporelle brute reste dans le cache SQLite ; le journal JSON ne porte
  que le résultat (~365 enregistrements/an), il ne devient jamais un entrepôt de
  mesures.
  - Nouveau paramètre de module `morfsync_url` (+ `morfsync_token` facultatif) :
    vide, aucune publication n'est faite. Voir `config/morfanalytics.example.json`.
  - Nouvelle classe `MeteoSyncPublisher` (`src/publish/`), lecture par jour
    `SampleStore::rangeForDay()`, statut exposé sous `publisher` dans `/status`.

## [0.8.0] - 2026-07-28

### Modifié

- **Cache déplacé sous `/var/lib/morfsystem/morfanalytics`** (doctrine du parc,
  voir `docs/fr/FILESYSTEM.md`). Le cache SQLite des échantillons est de l'**état
  persistant** généré par le service : quand `cache_dir` n'est pas fixé, il ne
  retombe plus sur le dossier courant (`/opt/morfanalytics`) mais sur l'état,
  distinct du programme (`/opt`) et de la config admin (`/etc`). L'unité systemd
  déclare `StateDirectory=morfsystem/morfanalytics`, que systemd crée possédé par
  l'utilisateur du service et expose via `$STATE_DIRECTORY`. Le paramètre
  `cache_dir` d'un module reste prioritaire.
  - **Migration** : déplacer un cache existant (`meteohub-cache.sqlite`) depuis
    `/opt/morfanalytics` vers `/var/lib/morfsystem/morfanalytics` avant de
    démarrer, ou fixer `cache_dir` sur l'ancien emplacement.

## [0.7.0] - 2026-07-28

### Modifié

- **Configuration regroupée sous `/etc/morfsystem/<service>`.** Tout le parc
  partage désormais un point d'entrée UNIQUE dans `/etc` (`/etc/morfsystem/`),
  qui contient le fichier partagé `morfsystem.json` et un sous-dossier par
  service, au lieu d'un `/etc/<service>` par service à la racine de `/etc`. Sous
  Windows : `%ProgramData%\morfsystem\<service>`. Les données restent sous
  `/opt/<service>`. L'ancien `/etc/<service>` est adopté à l'installation
  (`migrate_from`).

## [0.6.5] - 2026-07-27

### Ajouté

- **`/status` déclare l'API métier** (`GET /analyses`, `POST /analyze`,
  `POST /data/cleanup`), en plus de l'interface web déjà annoncée. Un observateur
  découvre ainsi non seulement que morfAnalytics existe et où l'ouvrir, mais quoi
  l'appeler - le dernier élément du principe « chaque service annonce ce qu'il
  sait faire ET comment on l'appelle » (morfBeacon 0.5.0).

### Modifié

- **Le détail annoncé (interface web + API) est défini en un seul point**
  (`SelfDescription.h`, `fillAnnouncedDetail`), appelé par le heartbeat
  (`Service`) **et** par `/status` (`HttpServer`, via `describeService` de
  morfBeacon). Le bloc `web_ui` était jusqu'ici écrit **à la main aux deux
  endroits**, mêmes valeurs recopiées : la moindre modification pouvait diverger.
  Un observateur voyait potentiellement une interface annoncée par le heartbeat
  et décrite différemment par `/status`.

### Vérifié

`/status` d'un morfAnalytics réel émet `web_ui` et `api` identiques à ce que le
heartbeat annonce, depuis la source unique.

## [0.6.4] - 2026-07-26

### Modifié

- **Page d'analyses réorganisée autour de l'interprétation.** Une synthèse de
  la situation locale ouvre désormais la page (température, tendances, alertes
  locales et prévision). Les analyses qui construisent encore leur historique
  affichent une progression « En apprentissage » avec les jours déjà collectés
  et le seuil restant, au lieu de ressembler à une erreur. Les opérations sur le
  cache sont regroupées sous « Maintenance avancée », repliée par défaut.

## [0.6.3] - 2026-07-26

### Ajouté

- **Chaleur et humidex.** Niveau de chaleur locale déduit de la température et
  de l'humidité, avec humidex lisible dans le cartouche.
- **Sécheresse atmosphérique.** Déficit de pression de vapeur (VPD), qui mesure
  le pouvoir asséchant de l'air. Il est explicitement présenté comme un
  indicateur local et non comme un danger officiel de feu : pluie, vent et état
  de la végétation ne sont pas mesurés par la station.

## [0.6.2] - 2026-07-25

### Corrigé

- **Valeurs longues dans les cartouches d'analyses.** Elles restent alignées à
  droite sans couper les mots. Lorsqu'une valeur ne peut pas cohabiter avec son
  libellé - par exemple une tendance descriptive - elle est placée sur la ligne
  suivante, toujours alignée à droite, sans chevauchement.

## [0.6.1] - 2026-07-25

### Corrigé

- **Cartouches de résultats de la page d'analyses.** Les valeurs longues, dont
  une tendance de température descriptive, reviennent désormais à la ligne dans
  leur cartouche au lieu de déborder de celui-ci.

## [0.6.0] - 2026-07-23

### Ajouté

- **Nettoyage du cache (`POST /data/cleanup`) et section « Gestion du cache »
  sur la page.** Trois opérations, qui n'agissent **que sur la copie locale** -
  les mesures d'origine, sur l'appareil, ne sont jamais touchées, le collecteur
  n'émettant que des GET :
  - *Mesures aberrantes* : recherche puis neutralisation des relevés portant une
    pression physiquement impossible (capteur en panne : `0 hPa`, `0 °C`). La
    ligne entière est neutralisée, ces zéros n'étant pas des mesures.
  - *Neutralisation d'une plage* : les valeurs d'une période (et éventuellement
    d'un seul canal) sont marquées manquantes, avec comptage préalable
    (`dry_run`).
  - *Purge totale* : cache vidé (mesures + curseurs), reconstruit intégralement
    depuis l'appareil au cycle de collecte suivant.

  Le nettoyage partiel **neutralise** (valeurs mises à `NULL`) au lieu de
  supprimer les lignes : la reprise de collecte se déduit de `MAX(idx)` par
  jour, et des lignes supprimées seraient re-téléchargées depuis l'ESP32 au
  cycle suivant. Une ligne neutralisée reste en place, et l'import en
  `OR IGNORE` ne la réécrit jamais.

- **Filtre de plausibilité à l'import.** Le collecteur marque manquante toute
  valeur physiquement impossible (température hors ±60 °C, humidité hors
  0-100 %, pression hors 300-1200 hPa) ; une pression hors bornes invalide le
  relevé entier, signature d'un capteur hors service. Les pannes futures
  n'entrent donc plus dans le cache - le nettoyage manuel rattrape l'historique
  déjà importé.

- **Analyse « Tendance de température » (`temp_trend`).** Variations sur 1 h et
  3 h, écart avec la veille à la même heure (pour séparer un changement de
  masse d'air du cycle jour/nuit), et libellé de tendance. Pendant côté
  thermomètre de la tendance barométrique.

### Modifié

- **Page d'analyses.** Heure de la mesure affichée sous les conditions
  actuelles ; heures restantes avant l'aube sur le risque de gelée ; période
  couverte sous les records ; horodatage « Analyses actualisées » et bouton
  *Actualiser* dans l'en-tête.

### Corrigé

- **`daily_cycle.days_counted` annonçait la largeur de la fenêtre demandée**,
  pas le nombre de journées réellement observées : sur un historique plus court
  que la fenêtre, les deux divergent. Le compte porte désormais sur les jours
  effectivement vus.

## [0.5.1] - 2026-07-21

### Corrigé

- **Le cache de travail était versionné.** `cache/meteohub-cache.sqlite` et ses
  fichiers `-shm` / `-wal` étaient suivis par Git. SQLite réécrivant ces deux
  derniers à chaque ouverture, le dépôt affichait un fichier modifié **à chaque
  exécution du service** - un bruit permanent sans aucune information.

  Plus gênant : un clone neuf héritait du cache d'une autre machine au lieu de
  partir vide. Cela contredit le principe du projet, qui pose que morfAnalytics
  ne possède jamais la vérité des données et travaille sur une copie
  reconstructible depuis l'équipement.

  Les fichiers restent sur disque, ne sont plus suivis, et `cache/` est ignoré.
  Le service crée le dossier au démarrage (`QDir::mkpath`) : vérifié en
  démarrant depuis un emplacement sans cache - dossier et base créés seuls,
  `/status` répond.

## [0.5.0] - 2026-07-21

### Ajouté

- **Déclaration de l'interface Web (capacité `web_ui`).** morfAnalytics sert une
  page d'accueil ; il l'annonce désormais, et un observateur peut proposer un
  lien vers les analyses **sans rien connaître de morfAnalytics**.

  La capacité `advanced_analysis` est conservée : c'est par elle que MeteoHub
  détecte ce service, par capacité et jamais par nom.

- Le bloc `web_ui` est publié dans `/status`. morfAnalytics sert son **propre**
  `/status` plutôt que le `StatusServer` de morfBeacon : il doit donc fournir ce
  détail lui-même, sans quoi il annoncerait une capacité dont le moyen
  d'ouverture resterait introuvable.

## [0.6.6] - 2026-07-27
### Ajouté

- **La version s'affiche dans l'en-tête de la page** (pastille à côté du titre),
  en plus de la carte Service, pour la lire d'un coup d'œil comme dans les
  autres services du parc.

### Modifié

- **Plus aucun tiret cadratin dans l'interface** : tous remplacés par le trait
  d'union simple, conformément à la convention de rédaction du parc.


## [0.5.3] - 2026-07-22

### Corrigé

- **Un module qui ne démarre pas se voit dans le journal.** L'échec d'ouverture
  du cache SQLite restait muet : le service affichait « 1 module(s) », l'interface
  renvoyait vers `source_url`, et la vraie cause - un dossier `/opt` possédé par
  root où le cache était incréable - ne figurait nulle part. Le module logue
  désormais le chemin et la raison (`qCritical`), et le registre signale tout
  `start()` en échec. L'enquête d'aujourd'hui aurait tenu en une ligne de
  `journalctl`.
## [0.5.2] - 2026-07-22
### Modifié

- **Installation, mise à jour et désinstallation par `./service.py`** - point
  d'entrée unique multiplateforme (morfdeploy), en remplacement des scripts
  `install-service.sh`/`.ps1`. Le binaire de ce service est inchangé ; seul son
  mode de déploiement évolue.
- **La configuration vit désormais dans `/etc/morfanalytics`** (convention Linux),
  séparée du binaire dans `/opt/morfanalytics`. Le déplacement est déclaré : la config
  existante est adoptée, jamais écrasée.
- **Enrichissement à la mise à jour** : une clé introduite par une nouvelle
  version est ajoutée avec sa valeur par défaut, sans jamais toucher vos réglages.

## [0.4.1] - 2026-07-20

### Corrigé

- **`docs/fr/ARCHITECTURE.md` décrivait le template et non morfAnalytics** :
  le schéma citait `ExampleModule` (inexistant ici) et les routes HTTP étaient
  données « à titre d'exemple ». Le document décrit désormais `AnalyticsModule`
  (type `analytics`) et les routes réelles `GET /analyses` et `POST /analyze`.

## [0.4.0] - 2026-07-19

### Ajouté

- **Annonce de la capacité `advanced_analysis`** dans le heartbeat morfBeacon.
  C'est par elle que MeteoHub reconnaît le service, et non par son nom : celui-ci
  est librement modifiable (licence GPL), et une reconnaissance fondée sur le nom
  cesserait de fonctionner au premier renommage. Renommer `app_name` en « Mon
  Analyse Météo » n'interrompt donc plus l'intégration ; MeteoHub affichera ce
  nom dans son menu. Nécessite morfBeacon ≥ 0.2.0 (copie vendorée resynchronisée).
- **Lien « ← Retour à MeteoHub »** en tête de la page web. MeteoHub ouvre ce
  service dans le **même onglet** pour ne pas accumuler d'onglets ; sans ce lien,
  seul le bouton « précédent » du navigateur permettait de revenir. L'adresse
  utilisée est celle de la source collectée (`source_url`) - la seule que ce
  service connaisse.

### Compatibilité

- Un MeteoHub à partir de la version 1.12.0 ne détecte que les services
  annonçant `advanced_analysis` : les versions de morfAnalytics antérieures à
  0.4.0 ne sont plus découvertes automatiquement. Elles restent joignables en
  saisissant leur adresse dans la page Système de MeteoHub.

## [0.3.3] - 2026-07-19

### Corrigé

- **La mise à jour ne livrait jamais les nouveaux paramètres de configuration.**
  `update-service.sh` ne recopiait que le binaire et laissait
  `/opt/morfanalytics/morfanalytics.json` intact, par souci de préserver les
  réglages locaux. Conséquence : les paramètres apparus depuis l'installation -
  `source_url` et `altitude_m`, introduits en 0.2.0 et 0.3.x - restaient absents
  indéfiniment, et la collecte ne démarrait jamais **sans que rien ne le
  signale**. La mise à jour **complète** désormais la configuration
  (`merge-config.py`) : les valeurs déjà en place ne sont jamais modifiées, les
  clés manquantes sont ajoutées puis listées, et une sauvegarde est prise avant
  toute écriture.
- **L'unité systemd n'était pas rafraîchie non plus.** Une modification du
  fichier `.service` dans le dépôt ne parvenait jamais à `/etc/systemd/system`.
- **`source_url` ne porte plus d'adresse d'exemple dans la configuration type.**
  Elle valait `http://192.168.1.42` : une adresse plausible mais fausse, que la
  fusion aurait injectée telle quelle dans les installations existantes, avec
  une erreur ressemblant à une panne réseau. Le champ est vide par défaut, ce
  que le service interprète déjà comme « aucune collecte ».

### Ajouté

- **Scripts de désinstallation complète** (`scripts/linux/uninstall-service.sh`,
  `scripts/windows/uninstall-service.ps1`), pour repartir d'une installation
  vierge. Le `--uninstall` des installeurs se contente de retirer le service et
  **conserve** le dossier d'installation ; ces scripts retirent aussi le
  binaire, la configuration et le cache. Options `--keep-config` (sauvegarde la
  configuration) et `--dry-run` (montre sans supprimer). Le clone git n'est
  jamais touché, et le cache étant une copie, sa suppression ne perd rien.

### Modifié

- **Le dépôt n'est plus présenté comme un modèle à cloner.** morfAnalytics est un
  service à part entière : les scripts de clonage (`new-service.sh`/`.ps1`), le
  guide « créer votre service » et le vocabulaire de squelette/template ont été
  retirés de la documentation, du CMakeLists, de l'aide en ligne de commande et
  des commentaires. `ROADMAP.md` et `CONTRIBUTING.md` sont réécrits pour ce
  qu'est le projet, `CONTRIBUTING.md` expliquant notamment comment ajouter une
  analyse.

## [0.3.2] - 2026-07-19

### Corrigé

- **La collecte échouait sur l'appareil réel** (« Operation timed out », aucune
  mesure importée). Les lots étaient demandés par 2000 enregistrements, alors que
  MeteoHub abandonne sa réponse au-delà d'environ 300 : la requête se terminait
  sans le moindre octet. Un lot vaut désormais **250 enregistrements**, valeur
  mesurée sûre sur le matériel. Une journée complète demande six requêtes au lieu
  d'une, ce qui est le prix à payer pour ne jamais dépendre d'une taille de
  réponse que l'appareil ne sait pas tenir.
- **Délai d'attente porté de 20 à 45 secondes.** L'ESP32 lit sa carte SD tout en
  servant sa propre interface web ; plusieurs secondes par requête sont normales.

### Validé sur le matériel

Collecte complète depuis un MeteoHub réel (`meteohub.local`, firmware 1.11.2) :
6963 mesures sur 5 journées importées sans erreur, le cycle suivant ne reprenant
que la seule mesure nouvelle. Les cinq analyses de conditions et de prévision
locale produisent des résultats cohérents ; les six analyses climatologiques
annoncent correctement « historique insuffisant » avec la profondeur requise,
5 journées ne suffisant pas à leurs seuils de 7 à 30 jours.

## [0.3.1] - 2026-07-19

### Corrigé

- **Une altitude nulle n'est plus confondue avec une altitude non renseignée.**
  L'absence du paramètre était détectée en testant `altitude_m ≈ 0`, si bien
  qu'une station réellement au niveau de la mer - une valeur parfaitement
  légitime - était signalée à tort comme mal configurée dans les analyses de
  pression. C'est désormais la *présence* de la clé dans la configuration qui
  fait foi (`AnalysisContext::altitudeKnown`).

### Modifié

- L'avertissement sur l'altitude manquante indique ce qui est réellement en jeu
  (environ **0,12 hPa par mètre**) au lieu de laisser entendre que toute
  prévision est faussée : à quelques mètres l'écart est négligeable, il ne le
  devient qu'à partir de quelques dizaines de mètres.
- `GET /modules` expose `altitude_known` à côté de `altitude_m`.
- L'exemple de configuration et les README utilisent 8 m comme valeur
  d'illustration, à adapter à chaque installation.

## [0.3.0] - 2026-07-19

### Ajouté

- **Moteur d'analyse enfichable** (`IAnalysis`, `AnalysisRegistry`). Le moteur
  ignore la météo : les analyses ne manipulent qu'une série temporelle générique
  à canaux nommés (`Series`). Le jeu météo est enregistré par un unique appel à
  `registerMeteoAnalyses()` ; un autre projet enregistre le sien sans toucher au
  moteur.
- **Formules météorologiques** (`MeteoMath`), isolées en fonctions pures :
  point de rosée (Magnus-Tetens), humidité absolue, humidex, pression ramenée au
  niveau de la mer, codes de tendance barométrique de l'OMM, algorithme Zambretti.
- **Cinq analyses de conditions et de prévision locale** : conditions actuelles
  enrichies (`current`), tendance barométrique avec alerte de chute rapide
  (`pressure_trend`), prévision locale Zambretti (`zambretti`), risque de
  brouillard (`fog_risk`), risque de gelée par extrapolation du refroidissement
  nocturne (`frost_risk`).
- **Six analyses climatologiques** - celles que l'appareil ne peut pas calculer
  lui-même, faute de profondeur d'historique : normale glissante du jour de
  l'année et écart du jour (`normals`), degrés-jours de chauffage et de
  climatisation par mois (`degree_days`), amplitude thermique diurne
  (`diurnal_amplitude`), records datés (`records`), jours de gel, fortes
  chaleurs, nuits tropicales et séries consécutives (`streaks`), cycle journalier
  moyen (`daily_cycle`).
- **Analyse de complétude** (`data_quality`) : journées complètes, partielles et
  trous de collecte. Les journées de début et de fin de fenêtre en sont exclues,
  étant tronquées par la fenêtre elle-même et non par un défaut de collecte.
- **Route `GET /analyses`** : catalogue des analyses (identifiant, titre, groupe,
  profondeur d'historique requise). La page web se construit à partir de cette
  liste et n'en code aucune en dur.
- **Page web d'analyses** servie par `GET /`, sans aucune ressource externe :
  cartes par groupe, courbe du cycle journalier, barres des degrés-jours,
  tableaux de records et de séries.

### Modifié

- **`POST /analyze` exécute réellement les analyses** au lieu de répondre
  `not_implemented`.
- Une analyse manquant d'historique répond `ok: false` avec la raison et la
  profondeur requise, sans code d'erreur HTTP : le service a bien répondu, c'est
  le résultat qui n'est pas calculable.

### Limitations connues

- Les analyses reposent sur trois grandeurs seulement (température, humidité,
  pression). Sans vent ni ensoleillement, Zambretti et les risques de brouillard
  et de gelée restent des **indications locales**, pas des prévisions. Chaque
  résultat porte la note correspondante.
- Sans `altitude_m` renseignée, la pression n'est pas réellement ramenée au
  niveau de la mer et Zambretti est faussé dès que la station n'est pas au bord
  de mer. Le cas est signalé dans le résultat et dans la page.
- La publication des résultats vers morfSync reste à écrire.

## [0.2.0] - 2026-07-19

### Ajouté

- **Collecte incrémentale de l'historique de MeteoHub** (`MeteoHubCollector`) :
  le service recopie les mesures de l'appareil dans un cache de travail local et
  ne redemande **jamais** ce qu'il détient déjà. Chaque cycle compare, jour par
  jour, le nombre de mesures annoncé par l'appareil à celui présent en cache, et
  ne télécharge que l'écart. Sans nouveauté, un cycle ne coûte qu'une requête.
  Les requêtes sont séquentielles, afin de ne pas saturer l'ESP32 qui sert par
  ailleurs sa propre interface web.
- **Cache de travail local en SQLite** (`SampleStore`) : une copie, jamais la
  source de vérité. Il peut être supprimé et reconstruit intégralement depuis
  l'appareil sans aucune perte.
- **Reprise de collecte par `(jour, index)` et non par horodatage.** Un
  horodatage ne peut pas servir de repère fiable : il recule lors d'un recalage
  d'horloge et se répète lors du passage à l'heure d'hiver, ce qui ferait sauter
  ou dupliquer des mesures. Les fichiers journaliers de MeteoHub étant écrits en
  ajout seul, la position d'une mesure dans son fichier ne change jamais. La
  clé primaire `(jour, index)` rend de plus l'import idempotent : réimporter une
  plage déjà connue ne crée aucun doublon.
- **Page d'accueil `GET /`** : état du service et de la collecte (source, nombre
  de mesures en cache, période couverte, dernière collecte). C'est la cible du
  lien « Analyse avancée » affiché par MeteoHub lorsqu'il détecte le service.
  Page autonome, sans ressource externe : elle reste consultable sur un réseau
  local sans accès Internet.
- **Série temporelle générique `Series`** : les analyses ne manipulent que des
  canaux nommés, sans aucune notion de météo, afin que le moteur soit
  réutilisable par d'autres projets de l'écosystème.
- **Paramètres de module `source_url` et `altitude_m`** (voir
  `config/morfanalytics.example.json`).

### Modifié

- **Le cache n'est plus alimenté via morfSync.** L'appareil n'est pas client
  morfSync : l'enveloppe de synchronisation (UUID, révision, origine) pèserait
  plus que la mesure elle-même, écrite chaque minute sur un ESP32. Le service
  interroge donc directement l'API de MeteoHub en lecture seule ; morfSync est
  destiné à diffuser les **résultats d'analyse** à l'écosystème.

### Limitations connues

- Les **algorithmes d'analyse ne sont pas encore implémentés** : `POST /analyze`
  répond `not_implemented`. Cette version constitue la chaîne de collecte et son
  socle générique.
- La publication des résultats vers morfSync reste à écrire.

## [0.1.0] - Amorçage

### Ajouté

- **Amorçage de morfAnalytics** à partir de `morfTemplateService` : le moteur
  d'analyse de l'écosystème morfSystem. Service prêt à tourner (API HTTP, config
  JSON, annonce LAN via morfBeacon sous l'app `morfAnalytics` sur le port 45454).
- **Module `analytics`** (`AnalyticsModule`, remplace le module d'exemple) :
  squelette du moteur d'analyse - maintient un *cache de travail* (copie
  synchronisée en lecture seule, via morfSync) et exécute les analyses **à la
  demande** (`analyze()`). Les algorithmes réels (tendances, corrélations,
  anomalies…) et la synchro du cache sont des `TODO`.
- **Route `POST /analyze`** (stub) en remplacement de la route de démonstration.

### Principes (voir `../MORFSYSTEM_ARCHITECTURE.md`)

- morfAnalytics ne possède jamais la vérité des données ; MeteoHub (et les autres
  équipements) restent la source de vérité. L'équipement écrit, morfAnalytics lit.
- Présence optionnelle : aucune dépendance pour le fonctionnement nominal des
  équipements.

## [0.1.0] - 2026-07-16

### Ajouté

- **Squelette réutilisable de service morfSystem**, distillé de morfSensor et
  morfNotify : architecture identique, sans code métier.
- **Point d'extension `IModule`** + `ModuleFactory` + `ModuleRegistry` ; module
  de démonstration `ExampleModule` fonctionnel.
- **Serveur HTTP générique** (GET + POST avec corps) : `/status` (compatible
  morfBeacon), `/healthz`, `/modules`, `/modules/{id}`, `POST /example`.
- **Chargeur de configuration JSON** (`ServiceConfig`, liste `modules`).
- **Annonce LAN via morfBeacon** embarqué (vendoré dans `third_party/morf/beacon`).
- **Installation en service** : `scripts/linux/` (systemd) **et**
  `scripts/windows/install-service.ps1` (Planificateur de tâches, sans dépendance).
- **Scripts de clonage** `scripts/new-service.(sh|ps1)` : amorcent un nouveau
  projet en remplaçant tous les noms ; le résultat compile tel quel.
- Documentation FR (architecture, guide de création d'un service).
