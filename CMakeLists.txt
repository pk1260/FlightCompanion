cmake_minimum_required(VERSION 3.21)
project(FlightCompanion VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network Sql Test)
qt_standard_project_setup()

# ===== Core library: everything except the UI =====
qt_add_library(FlightCompanionCore STATIC
    src/model/Flight.h src/model/Flight.cpp
    src/api/FlightStatusClient.h src/api/FlightStatusClient.cpp
    src/service/FlightService.h src/service/FlightService.cpp
    src/storage/FlightStore.h
    src/storage/JsonFlightStore.h src/storage/JsonFlightStore.cpp
    src/storage/CborFlightStore.h src/storage/CborFlightStore.cpp
    src/storage/SqliteFlightStore.h src/storage/SqliteFlightStore.cpp
    src/amenities/AmenitiesProvider.h
    src/amenities/SqliteAmenitiesProvider.h src/amenities/SqliteAmenitiesProvider.cpp
    src/sync/SyncStrategy.h src/sync/SyncStrategy.cpp
    src/model/Weather.h src/model/Weather.cpp
    src/api/WeatherClient.h src/api/WeatherClient.cpp
    src/service/WeatherService.h src/service/WeatherService.cpp
)
target_include_directories(FlightCompanionCore PUBLIC src)
target_link_libraries(FlightCompanionCore PUBLIC Qt6::Core Qt6::Network Qt6::Sql)

# ===== The application =====
qt_add_executable(FlightCompanion
    src/main.cpp
    src/ui/MainWindow.h src/ui/MainWindow.cpp
    src/ui/FlightMapWidget.h src/ui/FlightMapWidget.cpp
)
target_link_libraries(FlightCompanion PRIVATE FlightCompanionCore Qt6::Widgets)
if(WIN32)
    enable_language(RC)
    target_sources(FlightCompanion PRIVATE resources/FlightCompanion.rc)
endif()

qt_add_resources(FlightCompanion "maps"
    PREFIX "/maps"
    BASE "resources"
    FILES "resources/ne_110m_land.geojson"
)

qt_add_resources(FlightCompanion "icons"
    PREFIX "/icons"
    BASE "resources/icons"
    FILES resources/icons/FlightCompanion.png
)

# ===== Unit tests =====
enable_testing()

function(add_flight_test name)
    qt_add_executable(${name} tests/${name}.cpp)
    target_link_libraries(${name} PRIVATE FlightCompanionCore Qt6::Test)
    target_compile_definitions(${name} PRIVATE
        TESTDATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/testdata"
    )
    add_test(NAME ${name} COMMAND ${name})
endfunction()

add_flight_test(test_flight)
add_flight_test(test_json_flight_store)
add_flight_test(test_sqlite_flight_store)
add_flight_test(test_sqlite_amenities_provider)
add_flight_test(test_sync_strategy)
add_flight_test(test_weather)

# ===== Benchmark =====
qt_add_executable(storage_benchmark tools/storage_benchmark.cpp)
target_link_libraries(storage_benchmark PRIVATE FlightCompanionCore)
target_compile_definitions(storage_benchmark PRIVATE
    TESTDATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/testdata"
)   