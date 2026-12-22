find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
find_package(Git QUIET)
if(NOT GAUL_BENCHMARK_REVISION AND GIT_FOUND AND EXISTS "${PROJECT_SOURCE_DIR}/.git")
  execute_process(COMMAND "${GIT_EXECUTABLE}" describe --always --dirty --abbrev=40
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}" OUTPUT_VARIABLE GAUL_BENCHMARK_REVISION
    OUTPUT_STRIP_TRAILING_WHITESPACE)
endif()

function(benchmark_worker name)
  gaul_program(${name} runner/trial.c)
  target_sources(${name} PRIVATE runner/memory.c binary/tasks.c
    runner/real.c continuous/tasks.c continuous/rotation.c multi/survival.c)
  if(WIN32)
    target_link_libraries(${name} PRIVATE psapi)
    set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
  endif()
  file(GENERATE OUTPUT "$<TARGET_FILE:${name}>.build" CONTENT
"${GAUL_BENCHMARK_REVISION}
${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER_VERSION}
$<CONFIG>
${CMAKE_C_FLAGS} $<$<CONFIG:Release>:${CMAKE_C_FLAGS_RELEASE}>$<$<CONFIG:Debug>:${CMAKE_C_FLAGS_DEBUG}>$<$<CONFIG:RelWithDebInfo>:${CMAKE_C_FLAGS_RELWITHDEBINFO}>$<$<CONFIG:MinSizeRel>:${CMAKE_C_FLAGS_MINSIZEREL}>
$<TARGET_FILE:gaul>
")
endfunction()

benchmark_worker(gaul_benchmark)
gaul_program(benchmark_local continuous/local.c)
target_sources(benchmark_local PRIVATE continuous/tasks.c)
if(WIN32)
  set_target_properties(benchmark_local PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
else()
  target_link_libraries(benchmark_local PRIVATE m)
endif()
add_executable(benchmark_front_cost multi/front_cost.c multi/survival.c
  continuous/rotation.c continuous/tasks.c)
if(NOT WIN32)
  target_link_libraries(benchmark_front_cost PRIVATE m)
endif()
foreach(worker adaptive robustness)
  gaul_program(benchmark_${worker} continuous/${worker}.c)
  target_sources(benchmark_${worker} PRIVATE continuous/tasks.c continuous/rotation.c
    continuous/basis.c continuous/recovery.c)
  if(WIN32)
    set_target_properties(benchmark_${worker} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
  else()
    target_link_libraries(benchmark_${worker} PRIVATE m)
  endif()
endforeach()
target_compile_definitions(benchmark_robustness PRIVATE BENCHMARK_WIDE)
if(BUILD_TESTING)
  add_test(NAME benchmark_local COMMAND Python3::Interpreter -B
    "${CMAKE_CURRENT_SOURCE_DIR}/continuous/test_local.py" "$<TARGET_FILE:benchmark_local>")
  set_tests_properties(benchmark_local PROPERTIES ENVIRONMENT "OMP_NUM_THREADS=1")
  add_test(NAME benchmark_robustness COMMAND Python3::Interpreter -B
    "${CMAKE_CURRENT_SOURCE_DIR}/continuous/test_robustness.py"
    "$<TARGET_FILE:benchmark_robustness>")
  add_executable(benchmark_basis continuous/test_basis.c continuous/basis.c continuous/recovery.c)
  if(NOT WIN32)
    target_link_libraries(benchmark_basis PRIVATE m)
  endif()
  add_test(NAME benchmark_basis COMMAND benchmark_basis)
  add_test(NAME benchmark_basis_replay COMMAND Python3::Interpreter -B
    "${CMAKE_CURRENT_SOURCE_DIR}/continuous/test_basis.py"
    "$<TARGET_FILE:benchmark_adaptive>")
  add_test(NAME benchmark_rotation COMMAND Python3::Interpreter -B
    "${CMAKE_CURRENT_SOURCE_DIR}/continuous/test_rotation.py"
    "$<TARGET_FILE:benchmark_adaptive>")
  add_test(NAME benchmark_adaptive COMMAND Python3::Interpreter -B
    "${CMAKE_CURRENT_SOURCE_DIR}/continuous/adaptive.py"
    "$<TARGET_FILE:benchmark_adaptive>" "$<TARGET_FILE:gaul_benchmark>" --smoke)
  add_executable(benchmark_binary binary/test_tasks.c binary/tasks.c)
  add_test(NAME benchmark_binary COMMAND benchmark_binary)
  add_executable(benchmark_real continuous/test_tasks.c continuous/tasks.c)
  gaul_program(benchmark_cost continuous/local_cost.c)
  target_sources(benchmark_cost PRIVATE continuous/tasks.c)
  if(NOT WIN32)
    target_link_libraries(benchmark_real PRIVATE m)
    target_link_libraries(benchmark_cost PRIVATE m)
  else()
    set_target_properties(benchmark_cost PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
  endif()
  add_test(NAME benchmark_real COMMAND benchmark_real)
  add_executable(benchmark_survival multi/test_survival.c multi/survival.c)
  add_test(NAME benchmark_survival COMMAND benchmark_survival)
  add_test(NAME benchmark_scaling COMMAND Python3::Interpreter -B
    "${CMAKE_CURRENT_SOURCE_DIR}/multi/test_scaling.py" "$<TARGET_FILE:gaul_benchmark>")
  add_test(NAME benchmark_timing COMMAND Python3::Interpreter -B
    "${CMAKE_CURRENT_SOURCE_DIR}/multi/test_timing.py" "$<TARGET_FILE:gaul_benchmark>")
  add_test(NAME benchmark_zdt COMMAND Python3::Interpreter -B
    "${CMAKE_CURRENT_SOURCE_DIR}/multi/test_zdt.py" "$<TARGET_FILE:gaul_benchmark>")
  add_test(NAME benchmark_cost COMMAND benchmark_cost)
  set_tests_properties(benchmark_cost PROPERTIES ENVIRONMENT "OMP_NUM_THREADS=1")
  benchmark_worker(benchmark_audit)
  target_compile_definitions(benchmark_audit PRIVATE GAUL_BENCH_TEST)
  add_test(NAME benchmark_runner COMMAND Python3::Interpreter -B
    "${CMAKE_CURRENT_SOURCE_DIR}/test_runner.py"
    "$<TARGET_FILE:gaul_benchmark>" "$<TARGET_FILE:benchmark_audit>")
  add_test(NAME benchmark_statistics COMMAND Python3::Interpreter -B
    "${CMAKE_CURRENT_SOURCE_DIR}/test_statistics.py" "$<TARGET_FILE:gaul_benchmark>"
    "${PROJECT_BINARY_DIR}/reports/benchmark-smoke.json")
endif()
