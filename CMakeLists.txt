cmake_minimum_required(VERSION 3.24)

project(VoidRayDesktop VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/utf-8)
endif()

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS
    Core
    Gui
    Widgets
    Qml
    Quick
    QuickControls2
    Network
    Sql
    Svg
)

find_package(Qt6 QUIET COMPONENTS Test)

qt_standard_project_setup(REQUIRES 6.8)

set(VOIDRAY_CORE_SOURCES
    src/core/Constants.h
    src/core/Models.h
    src/core/Models.cpp
    src/core/Formatters.h
    src/core/Formatters.cpp
    src/core/MaterialIconRenderer.h
    src/core/MaterialIconRenderer.cpp
    src/core/VoidRayLogger.h
    src/core/VoidRayLogger.cpp
    src/data/DatabaseManager.h
    src/data/DatabaseManager.cpp
    src/data/SettingsStore.h
    src/data/SettingsStore.cpp
    src/data/ShareLinkParser.h
    src/data/ShareLinkParser.cpp
    src/data/SubscriptionDecoder.h
    src/data/SubscriptionDecoder.cpp
    src/data/SubscriptionFetcher.h
    src/data/SubscriptionFetcher.cpp
    src/data/UniversalConfigBuilder.h
    src/data/UniversalConfigBuilder.cpp
    src/engine/SystemProxyManager.h
    src/engine/SystemProxyManager.cpp
    src/engine/CoreProcessManager.h
    src/engine/CoreProcessManager.cpp
    src/engine/CoreInstaller.h
    src/engine/CoreInstaller.cpp
    src/engine/RealDelayTester.h
    src/engine/RealDelayTester.cpp
    src/controller/VoidRayController.h
    src/controller/VoidRayController.cpp
)

add_library(voidray_core STATIC ${VOIDRAY_CORE_SOURCES})

target_include_directories(voidray_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(voidray_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Sql
    Qt6::Svg
)

if(WIN32)
    target_link_libraries(voidray_core PUBLIC wininet shell32 advapi32)
endif()

target_compile_definitions(voidray_core PUBLIC
    VOIDRAY_APP_VERSION="${PROJECT_VERSION}"
)

set(VOIDRAY_PLATFORM_SOURCES)
if(WIN32)
    list(APPEND VOIDRAY_PLATFORM_SOURCES packaging/windows/voidray.rc)
endif()

qt_add_executable(voidray
    src/main.cpp
    src/MaterialIconProvider.h
    src/TrayManager.h
    src/TrayManager.cpp
    resources/resources.qrc
    ${VOIDRAY_PLATFORM_SOURCES}
)

set_source_files_properties(qml/theme/StarRayTheme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(voidray
    URI VoidRay
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/theme/StarRayTheme.qml
        qml/components/MaterialIcon.qml
        qml/components/StarRayCard.qml
        qml/components/StarRayCircleIconButton.qml
        qml/components/StarRaySwitch.qml
        qml/components/StarRayTextField.qml
        qml/components/StarRayEmptyStateCard.qml
        qml/components/ConnectionStatusPill.qml
        qml/components/LatencyPill.qml
        qml/components/ProtocolBadge.qml
        qml/components/ServerFlagAvatar.qml
        qml/components/CentralPowerButton.qml
        qml/components/VoidRayBottomBar.qml
        qml/components/ToastBanner.qml
        qml/components/CoreInstallDialog.qml
        qml/components/TunPermissionDialog.qml
        qml/screens/HomeScreen.qml
        qml/screens/ProfilesScreen.qml
        qml/screens/SettingsScreen.qml
        qml/screens/StatisticsScreen.qml
)

target_link_libraries(voidray PRIVATE
    voidray_core
    Qt6::Widgets
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Svg
)

set_target_properties(voidray PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    INSTALL_RPATH "$ORIGIN/../lib"
)

include(GNUInstallDirs)
option(VOIDRAY_BUNDLE_QT "Bundle Qt runtime libraries and QML plugins during cmake --install" OFF)

if(WIN32)
    set(VOIDRAY_RUNTIME_DEST ".")
else()
    set(VOIDRAY_RUNTIME_DEST "${CMAKE_INSTALL_BINDIR}")
endif()

install(TARGETS voidray
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${VOIDRAY_RUNTIME_DEST}
)

if(UNIX AND NOT APPLE)
    install(FILES packaging/linux/voidray.desktop
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/applications
    )
    install(FILES resources/icons/voidray.png
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/512x512/apps
    )
endif()

if(VOIDRAY_BUNDLE_QT)
    qt_generate_deploy_qml_app_script(
        TARGET voidray
        OUTPUT_SCRIPT deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR
        DEPLOY_USER_QML_MODULES_ON_UNSUPPORTED_PLATFORM
    )
    install(SCRIPT ${deploy_script})
    if(UNIX AND NOT APPLE)
        install(PROGRAMS
            packaging/linux/install.sh
            packaging/linux/uninstall.sh
            DESTINATION .
        )
    endif()
endif()

if(Qt6Test_FOUND)
    enable_testing()
    add_executable(voidray_tests
        tests/test_voidray_core.cpp
    )
    target_link_libraries(voidray_tests PRIVATE
        voidray_core
        Qt6::Test
    )
    add_test(NAME voidray_core_tests COMMAND voidray_tests)
endif()
