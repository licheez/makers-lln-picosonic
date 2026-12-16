include_guard(GLOBAL)

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR avr)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(ARDUINO_FQBN "arduino:avr:nano:cpu=atmega328" CACHE STRING "Arduino AVR board FQBN")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES ARDUINO_FQBN ARDUINO_CLI)
find_program(ARDUINO_CLI NAMES arduino-cli REQUIRED)

execute_process(
        COMMAND "${ARDUINO_CLI}" board details --fqbn "${ARDUINO_FQBN}" --show-properties=expanded
        OUTPUT_VARIABLE board_properties
        COMMAND_ERROR_IS_FATAL ANY
)

# Extract an expanded board property supplied by Arduino CLI.
function(arduino_get_property key output)
    string(REPLACE "." "\\." key_pattern "${key}")
    string(REGEX MATCH "(^|\n)${key_pattern}=([^\r\n]+)" property "${board_properties}")
    if (NOT property)
        message(FATAL_ERROR "Arduino board property not found: ${key}")
    endif ()
    set(${output} "${CMAKE_MATCH_2}" PARENT_SCOPE)
endfunction()

arduino_get_property("build.core.path" ARDUINO_CORE)
arduino_get_property("build.variant.path" ARDUINO_VARIANT)
arduino_get_property("compiler.path" arduino_compiler_directory)
arduino_get_property("build.mcu" arduino_mcu)
arduino_get_property("build.f_cpu" ARDUINO_F_CPU)
arduino_get_property("build.board" ARDUINO_BOARD)
arduino_get_property("ide_version" ARDUINO_VERSION)

file(TO_CMAKE_PATH "${ARDUINO_CORE}" ARDUINO_CORE)
file(TO_CMAKE_PATH "${ARDUINO_VARIANT}" ARDUINO_VARIANT)
file(TO_CMAKE_PATH "${arduino_compiler_directory}" arduino_compiler_directory)
find_program(ARDUINO_CXX NAMES avr-g++
        PATHS "${arduino_compiler_directory}" NO_DEFAULT_PATH NO_CACHE REQUIRED)

set(CMAKE_CXX_COMPILER "${ARDUINO_CXX}")
set(CMAKE_CXX_FLAGS_INIT "-mmcu=${arduino_mcu}")
