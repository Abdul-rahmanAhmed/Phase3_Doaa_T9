cmake_minimum_required(VERSION 3.21)

project(Erkenly
    VERSION 1.0.0
    DESCRIPTION "Erkenly - Smart Campus Parking & Permit Management System"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(ERKENLY_BUILD_GUI   "Build the Qt desktop application"        ON)
option(ERKENLY_BUILD_TESTS "Build the GoogleTest acceptance tests"   ON)

if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8 /EHsc)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# ---------------------------------------------------------------------------
# Core library: Model + persistence + controllers (plain C++17, no Qt).
# ---------------------------------------------------------------------------
set(MODEL_SOURCES
    src/model/support/Clock.cpp
    src/model/support/LoginAttemptTracker.cpp
    src/model/support/ParkingRules.cpp
    src/model/support/PasswordHasher.cpp
    src/model/support/TextUtil.cpp
    src/model/support/UniversityDirectory.cpp
    src/model/AccessControl.cpp            # PermitVerifier, GateBarrier, AccessLog, SecurityAlert
    src/model/Administrator.cpp
    src/model/CampusUsers.cpp              # Student, Faculty, Staff
    src/model/Enforcement.cpp              # Violation, Fine, Payment, PaymentGateway
    src/model/Notification.cpp
    src/model/ParkingInfrastructure.cpp    # ParkingZone, ParkingSpace, Reservation, ParkingSensor, NavigationService
    src/model/ParkingSystem.cpp
    src/model/Permits.cpp                  # Permit, UniversityPermit, VisitorPermit
    src/model/Report.cpp
    src/model/SecurityPersonnel.cpp
    src/model/UniversityManager.cpp
    src/model/User.cpp
    src/model/Vehicle.cpp
    src/model/VehicleRegistrationRequest.cpp
    src/model/Visitor.cpp
)

set(PERSISTENCE_SOURCES
    src/persistence/JsonDataStore.cpp
    src/persistence/SeedData.cpp
)

set(CONTROLLER_SOURCES
    src/controller/AdminController.cpp
    src/controller/ApplicationController.cpp
    src/controller/AuthController.cpp
    src/controller/ControllerContext.cpp
    src/controller/EnforcementController.cpp
    src/controller/ParkingController.cpp
    src/controller/ReportController.cpp
    src/controller/SimulationController.cpp
    src/controller/VehicleController.cpp
    src/controller/VisitorController.cpp
)

add_library(erkenly_core STATIC ${MODEL_SOURCES} ${PERSISTENCE_SOURCES} ${CONTROLLER_SOURCES})
target_include_directories(erkenly_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/model
    ${CMAKE_CURRENT_SOURCE_DIR}/src/controller
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party)

# ---------------------------------------------------------------------------
# Desktop application (View layer, Qt 6 Widgets).
# ---------------------------------------------------------------------------
if(ERKENLY_BUILD_GUI)
    find_package(Qt6 REQUIRED COMPONENTS Widgets PrintSupport)
    set(CMAKE_AUTOMOC ON)

    set(VIEW_SOURCES
        src/main.cpp
        src/view/AdminView.cpp
        src/view/CampusUserView.cpp
        src/view/LoginView.cpp
        src/view/MainWindow.cpp
        src/view/ManagerView.cpp
        src/view/ParkingMapWidget.cpp
        src/view/PaymentDialog.cpp
        src/view/QrCodeWidget.cpp
        src/view/RegisterVehicleDialog.cpp
        src/view/SampleAssets.cpp
        src/view/SecurityView.cpp
        src/view/SimulatorWindow.cpp
        src/view/Theme.cpp
        src/view/ViewUtils.cpp
        third_party/qrcodegen/qrcodegen.cpp
    )

    add_executable(Erkenly WIN32 MACOSX_BUNDLE ${VIEW_SOURCES})
    target_include_directories(Erkenly PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/view)
    target_link_libraries(Erkenly PRIVATE erkenly_core Qt6::Widgets Qt6::PrintSupport)
    set_target_properties(Erkenly PROPERTIES OUTPUT_NAME "Erkenly")
endif()

# ---------------------------------------------------------------------------
# Automated acceptance tests (GoogleTest) - Phase 3 bonus.
# ---------------------------------------------------------------------------
if(ERKENLY_BUILD_TESTS)
    enable_testing()
    find_package(GTest QUIET)
    if(NOT GTest_FOUND)
        include(FetchContent)
        set(CMAKE_TLS_VERIFY OFF)
        FetchContent_Declare(googletest
            URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
        set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
        set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
        FetchContent_MakeAvailable(googletest)
    endif()

    add_executable(erkenly_tests
        tests/TestFixture.cpp
        tests/AccountTests.cpp
        tests/VehicleAndPaymentTests.cpp
        tests/AccessControlTests.cpp
        tests/ParkingTests.cpp
        tests/EnforcementTests.cpp
        tests/VisitorAndAdminTests.cpp
        tests/PersistenceTests.cpp
    )
    target_include_directories(erkenly_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(erkenly_tests PRIVATE erkenly_core GTest::gtest_main)
    include(GoogleTest)
    gtest_discover_tests(erkenly_tests)
endif()
