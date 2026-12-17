# SPDX-License-Identifier: GPL-2.0-or-later
# Standalone project installed alongside the OneMax and PSO sources.
cmake_minimum_required(VERSION 3.20)
project(GAULExamples LANGUAGES C)
# Resolve the enclosing package even if GAUL is also installed system-wide.
find_package(GAUL CONFIG REQUIRED HINTS "${CMAKE_CURRENT_LIST_DIR}/../../../.." NO_DEFAULT_PATH)
foreach(example IN ITEMS onemax onemax_mt19937 pso_sphere pso_fit)
  add_executable(${example} ${example}.c)
  target_link_libraries(${example} PRIVATE GAUL::gaul)
endforeach()
if(WIN32)
  foreach(example IN ITEMS onemax_mt19937 pso_sphere pso_fit)
    add_dependencies(${example} onemax)
  endforeach()
  add_custom_command(TARGET onemax POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "$<TARGET_FILE:GAUL::gaul>" "$<TARGET_FILE_DIR:onemax>" VERBATIM)
endif()
