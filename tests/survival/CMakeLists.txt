cmake_minimum_required(VERSION 3.20)
project(GAULSurvivalStudy LANGUAGES C CXX)
include(CTest)

# Expose the private survival routines in the study library only.
set(root "${CMAKE_CURRENT_SOURCE_DIR}/../..")
add_subdirectory("${root}" library EXCLUDE_FROM_ALL)
set_source_files_properties("${root}/src/ga_optim.c" TARGET_DIRECTORY gaul
  PROPERTIES HEADER_FILE_ONLY TRUE)
target_sources(gaul PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/probe.c")
add_executable(survival_study study.c policy.c)
target_link_libraries(survival_study PRIVATE GAUL::gaul)
if(WIN32)
  add_custom_command(TARGET survival_study POST_BUILD COMMAND ${CMAKE_COMMAND} -E
    copy_if_different "$<TARGET_FILE:gaul>" "$<TARGET_FILE_DIR:survival_study>")
endif()
add_test(NAME survival_contract COMMAND survival_study)
set_tests_properties(survival_contract PROPERTIES ENVIRONMENT "OMP_NUM_THREADS=1")
