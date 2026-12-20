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
        COMMAND "${GCOVR_COMMAND}" --root "${PROJECT_ROOT}" --filter "src/" --exclude-throw-branches
        --gcov-executable "\"${GCOV_COMMAND}\"" --json-summary "${summary}" --txt "${BUILD_ROOT}/coverage.txt"
        "${BUILD_ROOT}"
        WORKING_DIRECTORY "${PROJECT_ROOT}"
        COMMAND_ERROR_IS_FATAL ANY
)

file(READ "${summary}" coverage)
# Check exact project-wide counts so a rounded percentage cannot hide a gap.
foreach (metric IN ITEMS Line Function Branch)
    string(TOLOWER "${metric}" key)
    string(JSON total GET "${coverage}" "${key}_total")
    string(JSON covered GET "${coverage}" "${key}_covered")
    if (total LESS_EQUAL 0)
        message(SEND_ERROR "${metric} coverage: no data under src/. Check instrumentation and filters.")
    elseif (NOT covered EQUAL total)
        message(SEND_ERROR "${metric} coverage: ${covered}/${total}. The project requires 100%.")
    else ()
        message(STATUS "${metric} coverage: ${covered}/${total} (100%).")
    endif ()
endforeach ()
