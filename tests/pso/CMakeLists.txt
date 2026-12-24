cmake_minimum_required(VERSION 3.20)
project(GAULSwarmStudy LANGUAGES C CXX)
include(CTest)
find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
add_subdirectory(../.. library EXCLUDE_FROM_ALL)
if(GAUL_OPENMP)
  message(FATAL_ERROR "The DE comparison requires sequential evaluation")
endif()
add_executable(pso_failures failures.c)
target_compile_features(pso_failures PRIVATE c_std_99)
target_include_directories(pso_failures PRIVATE "$<TARGET_PROPERTY:gaul,INCLUDE_DIRECTORIES>")
if(WIN32)
  target_compile_definitions(pso_failures PRIVATE WIN32 GAUL_CMAKE_CONFIG)
else()
  target_link_libraries(pso_failures PRIVATE m)
endif()
add_test(NAME pso_failures COMMAND pso_failures)

add_executable(pso_coupled coupled.c)
target_link_libraries(pso_coupled PRIVATE GAUL::gaul)
if(WIN32)
  add_custom_command(TARGET pso_coupled POST_BUILD COMMAND ${CMAKE_COMMAND} -E
    copy_if_different "$<TARGET_FILE:gaul>" "$<TARGET_FILE_DIR:pso_coupled>")
endif()
add_executable(pso_study study.c)
# The documented study target builds everything needed by ctest -R ^pso_.
add_dependencies(pso_study pso_failures pso_coupled)
add_test(NAME pso_coupled COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/coupled_report.py"
  "${CMAKE_CURRENT_SOURCE_DIR}/../../docs/pso/coupled" --smoke "$<TARGET_FILE:pso_coupled>")
set_tests_properties(pso_coupled PROPERTIES TIMEOUT 180)
target_link_libraries(pso_study PRIVATE GAUL::gaul)
if(WIN32)
  add_custom_command(TARGET pso_study POST_BUILD COMMAND ${CMAKE_COMMAND} -E
    copy_if_different "$<TARGET_FILE:gaul>" "$<TARGET_FILE_DIR:pso_study>")
endif()
add_test(NAME pso_contract COMMAND pso_study --check)
add_test(NAME pso_replay COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/compare.py" "$<TARGET_FILE:pso_study>")
add_test(NAME pso_extended COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/extended_report.py" --smoke "$<TARGET_FILE:pso_study>")
add_test(NAME pso_api_boundaries COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/api_boundaries.py" "$<TARGET_FILE:pso_study>")
add_test(NAME pso_boundaries COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/boundary_report.py" --smoke "$<TARGET_FILE:pso_study>")
add_test(NAME pso_api_diversity COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/api_diversity.py" "$<TARGET_FILE:pso_study>")
add_test(NAME pso_diversity COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/diversity_report.py" --smoke "$<TARGET_FILE:pso_study>")
add_test(NAME pso_hybrid COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/hybrid_report.py" --smoke "$<TARGET_FILE:pso_study>")
add_test(NAME pso_local_search COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/local_report.py" --smoke "$<TARGET_FILE:pso_study>")
add_test(NAME pso_allocation COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/allocation_report.py" --smoke "$<TARGET_FILE:pso_study>")
add_test(NAME pso_continuation COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/continuation_report.py" --smoke "$<TARGET_FILE:pso_study>")
add_test(NAME pso_switching COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/switching_report.py" --smoke "$<TARGET_FILE:pso_study>")
add_test(NAME pso_joint COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/joint_report.py" --smoke "$<TARGET_FILE:pso_study>")
add_test(NAME pso_validation COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/validation_report.py" --smoke "$<TARGET_FILE:pso_study>")
add_test(NAME pso_million COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/million_report.py" --smoke "$<TARGET_FILE:pso_study>")
add_test(NAME pso_geometry COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/geometry_report.py" --smoke "$<TARGET_FILE:pso_study>")
add_test(NAME pso_race COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/race_report.py" --smoke "$<TARGET_FILE:pso_study>")
add_test(NAME pso_landscapes COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/landscape_report.py" --smoke "$<TARGET_FILE:pso_study>")
add_test(NAME pso_restarts COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/restart_report.py" --smoke "$<TARGET_FILE:pso_study>")
set_tests_properties(pso_geometry pso_race pso_landscapes pso_restarts PROPERTIES TIMEOUT 300)
set_tests_properties(pso_contract pso_replay pso_extended pso_api_boundaries pso_boundaries
  pso_diversity pso_api_diversity pso_hybrid
  pso_local_search pso_allocation pso_continuation pso_switching pso_joint pso_validation
  pso_million PROPERTIES TIMEOUT 120)
