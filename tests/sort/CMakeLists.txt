cmake_minimum_required(VERSION 3.20)
project(GAULSortStudy LANGUAGES C CXX)
include(CTest)
find_package(Threads REQUIRED)

# Only this standalone project substitutes the dispatcher. The normal GAUL
# build, its ABI, and installed packages must never include study controls.
set(root "${CMAKE_CURRENT_SOURCE_DIR}/../..")
add_subdirectory("${root}" library EXCLUDE_FROM_ALL)
set_source_files_properties("${root}/src/ga_qsort.c" TARGET_DIRECTORY gaul
  PROPERTIES COMPILE_DEFINITIONS "sort_population=shuffle_population")
target_sources(gaul PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/candidate.c")
add_executable(sort_study study.cpp)
target_compile_features(sort_study PRIVATE cxx_std_11)
target_link_libraries(sort_study PRIVATE GAUL::gaul Threads::Threads)
if(WIN32)
  add_custom_command(TARGET sort_study POST_BUILD COMMAND ${CMAKE_COMMAND} -E
    copy_if_different "$<TARGET_FILE:gaul>" "$<TARGET_FILE_DIR:sort_study>")
endif()
add_test(NAME sort_contract COMMAND sort_study)
