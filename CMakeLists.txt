cmake_minimum_required(VERSION 3.25)
project(ARKLauncher VERSION 0.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
if(MSVC)
    add_compile_options(/utf-8)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Concurrent)
find_program(DOTNET_EXECUTABLE dotnet REQUIRED)
add_custom_target(ark-kraken-worker ALL
    COMMAND ${CMAKE_COMMAND} -E env DOTNET_CLI_TELEMETRY_OPTOUT=1
        DOTNET_SKIP_FIRST_TIME_EXPERIENCE=1 DOTNET_CLI_HOME=${CMAKE_BINARY_DIR}/dotnet-home
        "${DOTNET_EXECUTABLE}" publish "${CMAKE_SOURCE_DIR}/tools/kraken-worker/ArkKrakenWorker.csproj"
        -c Release --no-self-contained --disable-build-servers -p:UseSharedCompilation=false
        -o "${CMAKE_BINARY_DIR}/kraken"
    COMMENT "Building isolated LibProsperoPKG decoder (unmodified upstream)")
add_library(Unicorn SHARED IMPORTED GLOBAL)
set_target_properties(Unicorn PROPERTIES
    IMPORTED_IMPLIB "${CMAKE_SOURCE_DIR}/third_party/unicorn/lib/unicorn_import.lib"
    IMPORTED_LOCATION "${CMAKE_SOURCE_DIR}/third_party/unicorn/lib/unicorn.dll"
    INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/third_party/unicorn/include")

function(add_experimental_engine target)
    add_dependencies(${target} ark-kraken-worker)
    target_sources(${target} PRIVATE src/execution/unicorn_runner.cpp
        src/loader/self_reader.cpp src/loader/pfs_reader.cpp src/loader/fih_reader.cpp
        src/loader/data_first_pfs.cpp src/loader/naps_reader.cpp)
    target_link_libraries(${target} PRIVATE Unicorn)
    add_custom_command(TARGET ${target} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:Unicorn>" "$<TARGET_FILE_DIR:${target}>")
    add_custom_command(TARGET ${target} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/third_party/unicorn/licenses" "$<TARGET_FILE_DIR:${target}>/licenses/unicorn")
endfunction()

qt_add_executable(ark-launcher WIN32
    src/application/main.cpp
    src/frontend/main_window.cpp
    src/frontend/main_window.hpp
    src/library/game_entry.hpp
    src/library/library_store.cpp
    src/library/library_store.hpp
    src/importer/import_service.cpp
    src/importer/import_service.hpp
    src/loader/experiment.cpp
    src/loader/pkg_reader.cpp
)

target_link_libraries(ark-launcher PRIVATE Qt6::Widgets Qt6::Concurrent)
target_include_directories(ark-launcher PRIVATE src)
add_experimental_engine(ark-launcher)

include(CTest)
if(BUILD_TESTING)
    if(EXISTS "${CMAKE_SOURCE_DIR}/third_party/research/ftpsrv-ps5.elf")
        qt_add_executable(homebrew-checks tests/homebrew_checks.cpp src/loader/experiment.cpp src/loader/pkg_reader.cpp)
        target_include_directories(homebrew-checks PRIVATE src)
        target_link_libraries(homebrew-checks PRIVATE Qt6::Core)
        add_experimental_engine(homebrew-checks)
        add_test(NAME homebrew-checks COMMAND homebrew-checks
            "${CMAKE_SOURCE_DIR}/third_party/research/ftpsrv-ps5.elf" "${CMAKE_BINARY_DIR}/homebrew-evidence")
    endif()
    qt_add_executable(loader-probe tools/testing/loader_probe.cpp src/loader/experiment.cpp src/loader/pkg_reader.cpp)
    target_include_directories(loader-probe PRIVATE src)
    target_link_libraries(loader-probe PRIVATE Qt6::Core)
    add_experimental_engine(loader-probe)
    qt_add_executable(importer-checks
        tests/importer_checks.cpp
        src/importer/import_service.cpp
        src/importer/import_service.hpp
    )
    target_include_directories(importer-checks PRIVATE src)
    target_link_libraries(importer-checks PRIVATE Qt6::Core Qt6::Concurrent)
    add_test(NAME importer-checks COMMAND importer-checks)
    qt_add_executable(loader-checks tests/loader_checks.cpp src/loader/experiment.cpp src/loader/pkg_reader.cpp)
    target_include_directories(loader-checks PRIVATE src)
    target_link_libraries(loader-checks PRIVATE Qt6::Core)
    add_experimental_engine(loader-checks)
    add_test(NAME loader-checks COMMAND loader-checks
        "${CMAKE_SOURCE_DIR}/tests/fixtures/loader"
        "${CMAKE_BINARY_DIR}/loader-evidence")
    qt_add_executable(frontend-experiment-checks
        tests/frontend_experiment_checks.cpp
        src/frontend/main_window.cpp src/frontend/main_window.hpp
        src/importer/import_service.cpp src/importer/import_service.hpp
        src/library/library_store.cpp
        src/loader/experiment.cpp src/loader/pkg_reader.cpp)
    target_include_directories(frontend-experiment-checks PRIVATE src)
    target_link_libraries(frontend-experiment-checks PRIVATE Qt6::Widgets Qt6::Concurrent)
    add_experimental_engine(frontend-experiment-checks)
    add_test(NAME frontend-experiment-checks COMMAND frontend-experiment-checks
        "${CMAKE_SOURCE_DIR}/tests/fixtures/loader/accessible.pkg")
    get_target_property(_qt_core_dll Qt6::Core IMPORTED_LOCATION_RELEASE)
    get_filename_component(_qt_bin_dir "${_qt_core_dll}" DIRECTORY)
    set_tests_properties(frontend-experiment-checks PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;QT_PLUGIN_PATH=${_qt_bin_dir}/../plugins;QT_FORCE_STDERR_LOGGING=1")
endif()
