cmake_minimum_required(VERSION 3.20)
project(GAULAntStudy LANGUAGES C CXX)
include(CTest)
find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
add_subdirectory(../.. library EXCLUDE_FROM_ALL)
add_executable(aco_study study.c permutation.c)
target_link_libraries(aco_study PRIVATE GAUL::gaul)
if(WIN32)
  add_custom_command(TARGET aco_study POST_BUILD COMMAND ${CMAKE_COMMAND} -E
    copy_if_different "$<TARGET_FILE:gaul>" "$<TARGET_FILE_DIR:aco_study>")
endif()
add_test(NAME aco_contract COMMAND aco_study --check)
add_test(NAME aco_replay COMMAND "${Python3_EXECUTABLE}"
  "${CMAKE_CURRENT_SOURCE_DIR}/verify.py" "$<TARGET_FILE:aco_study>")
set_tests_properties(aco_contract aco_replay PROPERTIES TIMEOUT 30)
add_test(NAME aco_permutations COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/compare.py" "$<TARGET_FILE:aco_study>")
set_tests_properties(aco_permutations PROPERTIES TIMEOUT 120)
add_test(NAME aco_timed COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/timed.py" "$<TARGET_FILE:aco_study>")
set_tests_properties(aco_timed PROPERTIES TIMEOUT 60)
add_test(NAME aco_crossovers COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/crossovers.py" "$<TARGET_FILE:aco_study>")
set_tests_properties(aco_crossovers PROPERTIES TIMEOUT 120)
add_test(NAME aco_local COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/crossovers.py" "$<TARGET_FILE:aco_study>" --local)
set_tests_properties(aco_local PROPERTIES TIMEOUT 120)
add_test(NAME aco_tsplib COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/check_tsplib.py" "$<TARGET_FILE:aco_study>")
set_tests_properties(aco_tsplib PROPERTIES TIMEOUT 60)
