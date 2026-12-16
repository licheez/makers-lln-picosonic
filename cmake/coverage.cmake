# Clear previous counters so the report describes this test run.
file(GLOB_RECURSE counters "${BUILD_ROOT}/*.gcda")
if (counters)
    file(REMOVE ${counters})
endif ()

execute_process(
        COMMAND "${CTEST_COMMAND}" --test-dir "${BUILD_ROOT}" --output-on-failure --no-tests=error
        COMMAND_ERROR_IS_FATAL ANY
)

find_program(GCOVR_COMMAND NAMES gcovr REQUIRED)
set(summary "${BUILD_ROOT}/coverage.json")
execute_process(
        COMMAND "${GCOVR_COMMAND}" --root "${PROJECT_ROOT}" --filter "src/"
        --gcov-executable "\"${GCOV_COMMAND}\"" --json-summary "${summary}" --txt "${BUILD_ROOT}/coverage.txt"
        "${BUILD_ROOT}"
        WORKING_DIRECTORY "${PROJECT_ROOT}"
        COMMAND_ERROR_IS_FATAL ANY
)

file(READ "${summary}" coverage)
string(JSON total GET "${coverage}" line_total)
string(JSON covered GET "${coverage}" line_covered)
if (total EQUAL 0)
    message(STATUS "Line coverage: no executable source lines yet.")
elseif (NOT covered EQUAL total)
    message(FATAL_ERROR "Line coverage: ${covered}/${total}. The project requires 100%.")
else ()
    message(STATUS "Line coverage: ${covered}/${total} (100%).")
endif ()
