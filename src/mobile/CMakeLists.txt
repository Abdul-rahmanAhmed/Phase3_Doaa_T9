# ---------------------------------------------------------------------------
# Erkenly mobile app (Qt Quick / QML, Material style) - built for Android with
# Qt for Android's qt-cmake (no Qt Creator needed), or on the desktop for testing.
# The phone keeps no data: it talks to the Erkenly desktop app over the Wi-Fi.
# ---------------------------------------------------------------------------
find_package(Qt6 6.4 REQUIRED COMPONENTS Quick QuickControls2 Network)
set(CMAKE_AUTOMOC ON)

qt_add_executable(ErkenlyMobile
    main.cpp
    ApiClient.cpp
    ApiClient.h
    QrImageProvider.cpp
    QrImageProvider.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/qrcodegen/qrcodegen.cpp
)

set(ERKENLY_QML_FILES
    qml/AlertsTab.qml
    qml/AppPage.qml
    qml/Banner.qml
    qml/CampusHome.qml
    qml/CampusMap.qml
    qml/Card.qml
    qml/ConnectPage.qml
    qml/DateTimeField.qml
    qml/FinesTab.qml
    qml/GateVisitorTab.qml
    qml/Hint.qml
    qml/KeepFocusVisible.qml
    qml/LoginPage.qml
    qml/Main.qml
    qml/MoreTab.qml
    qml/NotificationsPage.qml
    qml/ParkingTab.qml
    qml/PaymentPage.qml
    qml/PermitTab.qml
    qml/QrPage.qml
    qml/RegisterPage.qml
    qml/RegisterVehiclePage.qml
    qml/ReserveTab.qml
    qml/ResetPage.qml
    qml/SectionTitle.qml
    qml/SecurityHome.qml
    qml/StatusChip.qml
    qml/Style.qml
    qml/TabPage.qml
    qml/VehiclesPage.qml
    qml/VerifyPage.qml
    qml/VerifyTab.qml
    qml/ViolationTab.qml
    qml/VisitorFields.qml
    qml/VisitorPage.qml
)

# Serve every QML file as qrc:/ErkenlyMobile/<Name>.qml (without the qml/ folder).
foreach(qml_file IN LISTS ERKENLY_QML_FILES)
    get_filename_component(qml_name "${qml_file}" NAME)
    set_source_files_properties("${qml_file}" PROPERTIES QT_RESOURCE_ALIAS "${qml_name}")
endforeach()
set_source_files_properties(qml/Style.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(ErkenlyMobile
    URI ErkenlyMobile
    VERSION 1.0
    RESOURCE_PREFIX /
    QML_FILES ${ERKENLY_QML_FILES}
)

target_include_directories(ErkenlyMobile PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../third_party)
target_link_libraries(ErkenlyMobile PRIVATE Qt6::Quick Qt6::QuickControls2 Qt6::Network)

set_target_properties(ErkenlyMobile PROPERTIES
    OUTPUT_NAME "ErkenlyMobile"
    # The QML module folder is called ErkenlyMobile too, so put the program next to Erkenly.
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
    QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
    QT_ANDROID_VERSION_CODE 1
    QT_ANDROID_APP_NAME "Erkenly"              # name under the icon (Qt 6.8+)
    QT_ANDROID_PACKAGE_NAME "com.erkenly.mobile"
    # Apps that target Android 17 (SDK 37) are cut off from devices on the local Wi-Fi
    # (the PC) unless the user grants a separate "local network" permission; the phone
    # then just times out. Targeting Android 16 keeps the PC reachable on all versions.
    QT_ANDROID_TARGET_SDK_VERSION 36
)
