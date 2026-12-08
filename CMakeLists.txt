cmake_minimum_required(VERSION 3.21)

# =============================================================================
#  morfAnalytics - moteur d'analyse de l'ecosysteme morfSystem.
#
#  Recopie l'historique d'un equipement dans un cache de travail local, puis
#  execute a la demande des analyses sur cette copie. L'equipement reste la
#  source de verite : le service n'emet que des requetes de lecture.
#
#  Organisation des sources :
#      src/collect/    recopie incrementale depuis l'equipement
#      src/data/       cache de travail (SQLite) et serie temporelle generique
#      src/analysis/   moteur d'analyse et jeu d'analyses meteo
# =============================================================================

# Version pilotee par le fichier VERSION (convention morfSystem).
set(MORFANALYTICS_VERSION_FILE "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${MORFANALYTICS_VERSION_FILE}")
file(STRINGS "${MORFANALYTICS_VERSION_FILE}" MORFANALYTICS_VERSION_FROM_FILE LIMIT_COUNT 1)
string(STRIP "${MORFANALYTICS_VERSION_FROM_FILE}" MORFANALYTICS_VERSION_FROM_FILE)

project(morfAnalytics VERSION "${MORFANALYTICS_VERSION_FROM_FILE}" LANGUAGES CXX)

# --- Standard C++ ---------------------------------------------------------
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- Qt : generation automatique du moc (classes QObject) -----------------
set(CMAKE_AUTOMOC ON)

# Duree de compile pour /monitor : premier g++, pas un ninja deja a jour.
include("${CMAKE_CURRENT_SOURCE_DIR}/third_party/morf/morfdeploy/record_compile.cmake")
morf_enable_compile_recording()

# Core + Network : serveur HTTP entrant, client HTTP sortant, JSON.
# Sql : cache de travail local en SQLite (pilote QSQLITE, fourni avec Qt - aucune
# dependance supplementaire a installer sur le Raspberry Pi).
find_package(Qt6 REQUIRED COMPONENTS Core Network Sql)

# --- Dependance morfBeacon (annonce de presence sur le LAN) ---------------
# morfBeacon est EMBARQUE (copie vendoree) dans third_party/morf/beacon, lie
# statiquement : le projet se compile sans dependre d'aucun depot externe, a
# l'identique sous Windows, Linux x64 et Raspberry Pi (ARM64).
# Ne pas editer third_party/ ; resynchroniser avec scripts/sync-morf.(sh|ps1).
if(NOT TARGET morfBeacon::morfBeacon)
    add_subdirectory(third_party/morf/beacon)
endif()

# --- Bibliotheque ---------------------------------------------------------

add_library(morfAnalytics STATIC
    src/ModuleRegistry.cpp
    src/HttpServer.cpp
    src/pages/PortalPage.cpp
    src/pages/MeteoHubPage.cpp
    src/pages/MeteoGraphsPage.cpp         # onglet Graphiques du domaine meteo
    src/pages/SiteWatchPage.cpp
    src/pages/SiteWatchSettingsPage.cpp
    src/pages/GitHubSettingsPage.cpp
    src/pages/PhotoPage.cpp               # page de la specialisation Photo
    src/pages/WorldOutline.cpp            # contours des pays (genere), fond de la carte de /photo
    src/pages/MonitorPage.cpp             # page du domaine Monitor (historique machines)
    src/pages/GitHubPage.cpp              # page du domaine GitHub
    src/pages/Theme.cpp                   # palette et bascule clair / sombre communes
    src/Service.cpp
    src/ModuleFactory.cpp
    src/StatePaths.cpp                    # racine d'etat commune (/var/lib via StateDirectory)
    src/AnalyticsModule.cpp               # logique metier : moteur d'analyse
    src/PhotoAnalyticsModule.cpp          # specialisation Photo : lit morfPhoto, interprete
    src/MonitorModule.cpp                 # domaine Monitor : historise les metriques morfMonitor
    src/GitHubAnalyticsModule.cpp         # domaine GitHub : importe github-traffic depuis morfCollector
    src/data/SampleStore.cpp              # cache de travail local (SQLite)
    src/data/ForecastStore.cpp            # cache des previsions day-ahead (etape 9)
    src/data/AnnotationStore.cpp          # observations meteo humaines (etat JSON, hors cache)
    src/data/MonitorStore.cpp             # historique des metriques machines (SQLite)
    src/data/GitHubStore.cpp              # historique des metriques GitHub
    src/collect/MeteoHubCollector.cpp     # collecte incrementale depuis MeteoHub
    src/collect/ForecastCollector.cpp     # collecte des previsions day-ahead
    src/publish/MeteoSyncPublisher.cpp    # publication des syntheses journalieres vers morfSync
    # Header liste explicitement pour qu'AUTOMOC traite son Q_OBJECT de facon
    # fiable (il vit sous include/, hors du dossier de son .cpp).
    include/morfanalytics/publish/MeteoSyncPublisher.h
    src/analysis/AnalysisRegistry.cpp     # moteur d'analyse (generique)
    src/analysis/MeteoMath.cpp            # formules meteorologiques (pures)
    src/analysis/ForecastQuality.cpp      # indicateurs de qualite de prevision (purs)
    src/analysis/MeteoDiagnosis.cpp       # diagnostic meteo : situations + convergence des signaux
    src/analysis/MeteoEvents.cpp          # evenements temporels (croisements, tendances, regimes) - source commune
    src/analysis/MeteoQuality.cpp         # qualification des mesures (bornes, pic isole, exclusion) - non destructive
    src/analysis/MeteoAnalyses.cpp        # jeu d'analyses meteo
    src/analysis/GitHubInsights.cpp       # regles d'alerte GitHub - pure
    src/analysis/SiteWatchInsights.cpp    # analyse approfondie SiteWatch (anomalies, comparaisons, alertes) - pure
    src/data/SiteWatchAlertStore.cpp      # alertes SiteWatch : envoi suivi, reglages, retention (SQLite)
    include/morfanalytics/analysis/IAnalysis.h
    include/morfanalytics/analysis/AnalysisRegistry.h
    include/morfanalytics/analysis/GitHubInsights.h
    include/morfanalytics/analysis/SiteWatchInsights.h
    include/morfanalytics/data/SiteWatchAlertStore.h
    include/morfanalytics/analysis/MeteoMath.h
    include/morfanalytics/analysis/ForecastQuality.h
    include/morfanalytics/data/Series.h
    include/morfanalytics/data/SampleStore.h
    include/morfanalytics/data/ForecastStore.h
    include/morfanalytics/collect/MeteoHubCollector.h
    # Header liste explicitement : son Q_OBJECT doit passer par AUTOMOC.
    include/morfanalytics/collect/ForecastCollector.h
    include/morfanalytics/IModule.h
    include/morfanalytics/ModuleRegistry.h
    include/morfanalytics/ServiceConfig.h
    include/morfanalytics/ModuleFactory.h
    include/morfanalytics/HttpServer.h
    include/morfanalytics/pages/PortalPage.h
    include/morfanalytics/pages/MeteoHubPage.h
    include/morfanalytics/pages/MeteoGraphsPage.h
    include/morfanalytics/pages/SiteWatchPage.h
    include/morfanalytics/pages/SiteWatchSettingsPage.h
    include/morfanalytics/pages/GitHubSettingsPage.h
    include/morfanalytics/pages/PhotoPage.h
    include/morfanalytics/pages/WorldOutline.h
    include/morfanalytics/pages/MonitorPage.h
    include/morfanalytics/pages/GitHubPage.h
    include/morfanalytics/pages/Theme.h
    include/morfanalytics/PhotoAnalyticsModule.h
    # Header liste explicitement : son Q_OBJECT doit etre traite par AUTOMOC
    # (il vit sous include/, hors du dossier de son .cpp).
    include/morfanalytics/MonitorModule.h
    include/morfanalytics/GitHubAnalyticsModule.h
    include/morfanalytics/data/MonitorStore.h
    include/morfanalytics/data/GitHubStore.h
    include/morfanalytics/Service.h
    include/morfanalytics/AnalyticsModule.h # logique metier : moteur d'analyse
    include/morfanalytics/Version.h
)
add_library(morfAnalytics::morfAnalytics ALIAS morfAnalytics)

target_include_directories(morfAnalytics PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

target_link_libraries(morfAnalytics
    PUBLIC  Qt6::Core Qt6::Network Qt6::Sql
    PRIVATE morfBeacon::morfBeacon)

# Numero de version accessible depuis le code.
target_compile_definitions(morfAnalytics PUBLIC MORFANALYTICS_VERSION="${PROJECT_VERSION}")

if(MSVC)
    target_compile_options(morfAnalytics PRIVATE /utf-8)
endif()

# --- Cible service (le demon autonome) ------------------------------------
add_subdirectory(service)
morf_record_target_build(morfanalytics "morfAnalytics")

# --- Exemple (compile seulement en build autonome, pas via add_subdirectory) -
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(_morfanalytics_standalone ON)
else()
    set(_morfanalytics_standalone OFF)
endif()
option(MORFANALYTICS_BUILD_EXAMPLES "Compiler l'exemple de demonstration" ${_morfanalytics_standalone})

if(MORFANALYTICS_BUILD_EXAMPLES)
    add_subdirectory(examples/minimal)
endif()

# --- Tests unitaires (formules meteo) -------------------------------------
# Desactives par defaut : un build ordinaire ne les compile pas. Activer avec
#   cmake --preset <p> -DMA_BUILD_TESTS=ON && ctest --preset <p>
option(MA_BUILD_TESTS "Construire les tests unitaires (formules MeteoMath)" OFF)
if(MA_BUILD_TESTS)
    enable_testing()
    add_executable(meteomath_test test/meteomath_test.cpp)
    target_link_libraries(meteomath_test PRIVATE morfAnalytics)
    add_test(NAME meteomath COMMAND meteomath_test)

    add_executable(forecast_quality_test test/forecast_quality_test.cpp)
    target_link_libraries(forecast_quality_test PRIVATE morfAnalytics)
    add_test(NAME forecast_quality COMMAND forecast_quality_test)

    add_executable(analyses_test test/analyses_test.cpp)
    target_link_libraries(analyses_test PRIVATE morfAnalytics)
    add_test(NAME analyses COMMAND analyses_test)

    add_executable(githubinsights_test test/githubinsights_test.cpp)
    target_link_libraries(githubinsights_test PRIVATE morfAnalytics)
    add_test(NAME githubinsights COMMAND githubinsights_test)
    add_executable(sitewatchinsights_test test/sitewatchinsights_test.cpp)
    target_link_libraries(sitewatchinsights_test PRIVATE morfAnalytics)
    add_test(NAME sitewatchinsights COMMAND sitewatchinsights_test)

    add_executable(sitewatchalertstore_test test/sitewatchalertstore_test.cpp)
    target_link_libraries(sitewatchalertstore_test PRIVATE morfAnalytics)
    add_test(NAME sitewatchalertstore COMMAND sitewatchalertstore_test)

    add_executable(monitorstore_rollup_test test/monitorstore_rollup_test.cpp)
    target_link_libraries(monitorstore_rollup_test PRIVATE morfAnalytics)
    add_test(NAME monitorstore_rollup COMMAND monitorstore_rollup_test)

    add_executable(github_poll_async_test test/github_poll_async_test.cpp)
    target_link_libraries(github_poll_async_test PRIVATE morfAnalytics)
    add_test(NAME github_poll_async COMMAND github_poll_async_test)

    add_executable(meteoevents_test test/meteoevents_test.cpp)
    target_link_libraries(meteoevents_test PRIVATE morfAnalytics)
    add_test(NAME meteoevents COMMAND meteoevents_test)

    add_executable(meteodiagnosis_test test/meteodiagnosis_test.cpp)
    target_link_libraries(meteodiagnosis_test PRIVATE morfAnalytics)
    add_test(NAME meteodiagnosis COMMAND meteodiagnosis_test)

    add_executable(meteoquality_test test/meteoquality_test.cpp)
    target_link_libraries(meteoquality_test PRIVATE morfAnalytics)
    add_test(NAME meteoquality COMMAND meteoquality_test)

    add_executable(github_import_test test/github_import_test.cpp)
    target_link_libraries(github_import_test PRIVATE morfAnalytics)
    add_test(NAME github_import COMMAND github_import_test)

    add_executable(annotations_test test/annotations_test.cpp)
    target_link_libraries(annotations_test PRIVATE morfAnalytics)
    add_test(NAME annotations COMMAND annotations_test)

    add_executable(samplestore_generations_test test/samplestore_generations_test.cpp)
    target_link_libraries(samplestore_generations_test PRIVATE morfAnalytics)
    add_test(NAME samplestore_generations COMMAND samplestore_generations_test)

    add_executable(httpguards_test test/httpguards_test.cpp)
    target_link_libraries(httpguards_test PRIVATE morfAnalytics)
    add_test(NAME httpguards COMMAND httpguards_test)

    add_executable(meteohubrow_test test/meteohubrow_test.cpp)
    target_link_libraries(meteohubrow_test PRIVATE morfAnalytics)
    add_test(NAME meteohubrow COMMAND meteohubrow_test)
endif()
