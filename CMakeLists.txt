cmake_minimum_required(VERSION 3.21)

project(PicoSonic VERSION 1.0.0 LANGUAGES CXX)

option(MAKERS_LLN_NATIVE_TESTS "Build native unit tests" ON)
option(PICOSONIC_COVERAGE "Enable GCC line coverage for native tests" OFF)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(picosonic STATIC
        src/PicoSonic.h
        src/PicoSonic.cpp
        src/infrastructure/ArduinoAdapter.h
        src/infrastructure/ArduinoAdapter.cpp
        src/detail/EchoCapture.h
        src/detail/EchoCapture.cpp
)
target_include_directories(picosonic PUBLIC src)
target_compile_features(picosonic PUBLIC cxx_std_11)

if (PICOSONIC_COVERAGE AND (NOT MAKERS_LLN_NATIVE_TESTS OR CMAKE_CROSSCOMPILING))
    message(FATAL_ERROR "PICOSONIC_COVERAGE requires a native test build.")
endif ()

if (MAKERS_LLN_NATIVE_TESTS)
    if (CMAKE_CROSSCOMPILING)
        message(FATAL_ERROR "Use the native-tests preset to run host tests.")
    endif ()

    include(FetchContent)
    FetchContent_Declare(googletest
            GIT_REPOSITORY https://github.com/google/googletest.git
            GIT_TAG release-1.12.1
            GIT_SHALLOW TRUE
    )
    set(INSTALL_GTEST OFF CACHE BOOL "Install Google Test with PicoSonic")
    set(gtest_force_shared_crt ON CACHE BOOL "Use the shared MSVC runtime")
    function(picosonic_add_googletest)
        # Google Test 1.12.1 declares CMake 3.5 policy compatibility.
        if (CMAKE_VERSION VERSION_GREATER_EQUAL 4.0
                AND "${CMAKE_POLICY_VERSION_MINIMUM}" VERSION_LESS 3.10)
            set(CMAKE_POLICY_VERSION_MINIMUM 3.10)
        endif ()
        FetchContent_MakeAvailable(googletest)
    endfunction()
    picosonic_add_googletest()

    # Compile the production adapter against the simulated Arduino core on the host.
    target_include_directories(picosonic PRIVATE tests/support)

    enable_testing()
    add_executable(picosonic_tests
            tests/SmokeTests.cpp
            tests/ArduinoAdapterTests.cpp
            tests/EchoCaptureTests.cpp
            tests/PicoSonicTests.cpp
            tests/support/Arduino.h
            tests/support/FakeArduino.h
            tests/support/FakeArduino.cpp
    )
    target_link_libraries(picosonic_tests PRIVATE picosonic GTest::gtest_main)

    include(GoogleTest)
    gtest_discover_tests(picosonic_tests)

    if (PICOSONIC_COVERAGE)
        if (NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
            message(FATAL_ERROR "The native-coverage preset requires GCC and its matching gcov.")
        endif ()

        target_compile_options(picosonic PRIVATE --coverage)
        target_compile_options(picosonic_tests PRIVATE --coverage)
        target_link_options(picosonic_tests PRIVATE --coverage)

        execute_process(
                COMMAND "${CMAKE_CXX_COMPILER}" -print-prog-name=gcov
                OUTPUT_VARIABLE PICOSONIC_GCOV
                OUTPUT_STRIP_TRAILING_WHITESPACE
                COMMAND_ERROR_IS_FATAL ANY
        )
        if (NOT IS_ABSOLUTE "${PICOSONIC_GCOV}")
            get_filename_component(compiler_directory "${CMAKE_CXX_COMPILER}" DIRECTORY)
            find_program(gcov_path NAMES "${PICOSONIC_GCOV}"
                    HINTS "${compiler_directory}" REQUIRED)
            set(PICOSONIC_GCOV "${gcov_path}")
        endif ()
        file(TO_CMAKE_PATH "${PICOSONIC_GCOV}" PICOSONIC_GCOV)

        add_custom_target(coverage
                COMMAND "${CMAKE_COMMAND}"
                "-DPROJECT_ROOT=${CMAKE_CURRENT_SOURCE_DIR}"
                "-DBUILD_ROOT=${CMAKE_CURRENT_BINARY_DIR}"
                "-DCTEST_COMMAND=${CMAKE_CTEST_COMMAND}"
                "-DGCOV_COMMAND=${PICOSONIC_GCOV}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/coverage.cmake"
                DEPENDS picosonic_tests
                USES_TERMINAL
                VERBATIM
        )
    endif ()
elseif (CMAKE_SYSTEM_PROCESSOR STREQUAL "avr")
    target_compile_options(picosonic PRIVATE -Os)
    target_include_directories(picosonic PUBLIC "${ARDUINO_CORE}" "${ARDUINO_VARIANT}")
    target_compile_definitions(picosonic PUBLIC
            "F_CPU=${ARDUINO_F_CPU}"
            "ARDUINO=${ARDUINO_VERSION}"
            "ARDUINO_${ARDUINO_BOARD}"
            ARDUINO_ARCH_AVR
    )

    add_custom_target(arduino-smoke ALL
            COMMAND "${ARDUINO_CLI}" compile --fqbn "${ARDUINO_FQBN}"
            --build-path "${CMAKE_CURRENT_BINARY_DIR}/smoke"
            --library "${CMAKE_CURRENT_SOURCE_DIR}"
            "${CMAKE_CURRENT_SOURCE_DIR}/extras/validation/BuildSmokeTest"
            USES_TERMINAL
            VERBATIM
    )
endif ()
