cmake_minimum_required(VERSION 3.16)
project(SportEquipmentRental VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(ENABLE_COVERAGE "Enable GCC code coverage instrumentation" OFF)

if(MSVC)
    add_compile_options(/W4 /utf-8)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

if(ENABLE_COVERAGE)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        message(FATAL_ERROR "ENABLE_COVERAGE requires GCC and gcov")
    endif()
    add_compile_options(-O0 -g --coverage)
    add_link_options(--coverage)
endif()

find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets Sql)

add_library(rental_core STATIC
    src/rental_repository.cpp
    src/rental_service.cpp
    src/rental_types.cpp
    src/tariff.cpp
)
target_include_directories(rental_core PUBLIC src)
target_link_libraries(rental_core PUBLIC Qt6::Core Qt6::Sql)

add_library(rental_widgets STATIC
    src/main_window.cpp
    src/rental_window.ui
    src/equipment_form.ui
    src/client_form.ui
    src/issue_form.ui
)
set_target_properties(rental_widgets PROPERTIES AUTOUIC ON)
target_link_libraries(rental_widgets PUBLIC rental_core Qt6::Widgets)

add_executable(sport_rental src/main.cpp)
target_link_libraries(sport_rental PRIVATE rental_widgets)

include(CTest)
if(BUILD_TESTING)
    find_package(GTest CONFIG QUIET)
    if(NOT GTest_FOUND)
        include(FetchContent)
        if(POLICY CMP0135)
            cmake_policy(SET CMP0135 NEW)
        endif()
        set(BUILD_GMOCK OFF)
        set(INSTALL_GTEST OFF)
        if(MSVC)
            set(gtest_force_shared_crt ON)
        endif()
        FetchContent_Declare(googletest
            URL https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.18.0
            URL_HASH SHA256=6e3191c1455468b3fc35a417fb565c1c5071aee1b7e7f85e30cf48a98d37d8b5
        )
        FetchContent_MakeAvailable(googletest)
    endif()

    add_executable(rental_tests tests/rental_tests.cpp)
    target_link_libraries(rental_tests PRIVATE rental_core GTest::gtest)
    add_test(NAME rental_core COMMAND rental_tests)

    add_executable(gui_tests tests/gui_tests.cpp)
    target_link_libraries(gui_tests PRIVATE rental_widgets GTest::gtest)
    add_test(NAME rental_gui COMMAND gui_tests)

    add_test(NAME rental_help COMMAND sport_rental --help)
    set_tests_properties(rental_core rental_gui rental_help PROPERTIES TIMEOUT 30)
    set_tests_properties(rental_gui rental_help PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
