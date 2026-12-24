cmake_minimum_required(VERSION 3.20)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
  message(FATAL_ERROR "Use a separate build directory, e.g. cmake -S . -B build")
endif()

# Keep the release numbers in configure.in as the source of truth.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS configure.in)
file(STRINGS configure.in version_lines REGEX "^GA_(MAJOR|MINOR|LT_MINOR|PATCH)_VERSION=[0-9]+$")
foreach(line IN LISTS version_lines)
  string(REPLACE "=" ";" pair "${line}")
  list(GET pair 0 name)
  list(GET pair 1 ${name})
endforeach()
project(GAUL VERSION ${GA_MAJOR_VERSION}.${GA_MINOR_VERSION}.${GA_PATCH_VERSION} LANGUAGES C)
set(GA_VERSION_STRING "${GA_MAJOR_VERSION}.${GA_MINOR_VERSION}-${GA_PATCH_VERSION}")
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(CTest)
option(GAUL_BUILD_EXAMPLES "Build the portable GAUL examples" ON)

if(WIN32)
  set(posix_default OFF)
else()
  set(posix_default ON)
endif()
option(GAUL_PTHREADS "Enable POSIX worker threads" ${posix_default})
option(GAUL_FORK "Enable POSIX fork evaluation" ${posix_default})
option(GAUL_OPENMP "Enable OpenMP instead of pthreads" OFF)
option(GAUL_MPI "Enable MPI" OFF)
option(GAUL_SLANG "Enable S-Lang 2.3.3 or later" OFF)
if(WIN32 AND (GAUL_PTHREADS OR GAUL_FORK OR GAUL_OPENMP OR GAUL_MPI OR GAUL_SLANG))
  message(FATAL_ERROR "The optional backends currently require Linux. Use the default Windows options.")
endif()
if(GAUL_OPENMP AND GAUL_PTHREADS)
  message(FATAL_ERROR "OpenMP requires -DGAUL_PTHREADS=OFF")
endif()
if(GAUL_FORK)
  include(CheckSymbolExists)
  check_symbol_exists(fork "unistd.h" HAVE_FORK)
  if(NOT HAVE_FORK)
    message(FATAL_ERROR "GAUL_FORK requires POSIX fork()")
  endif()
endif()
set(HAVE_PTHREADS ${GAUL_PTHREADS})
set(USE_OPENMP ${GAUL_OPENMP})
set(HAVE_MPI ${GAUL_MPI})
set(HAVE_SLANG ${GAUL_SLANG})

string(TIMESTAMP GA_BUILD_DATE "%Y-%m-%d" UTC)
set(generated "${CMAKE_CURRENT_BINARY_DIR}/include")
configure_file(cmake/gaul_config.h.in "${generated}/gaul/gaul_config.h" @ONLY)

# One shared library, matching the layout of the Visual Studio solution.
add_library(gaul SHARED
  src/ga_aco.c src/ga_pso.c src/ga_local.c src/ga_bitstring.c src/ga_chromo.c src/ga_list.c src/ga_tree.c src/ga_climbing.c src/ga_compare.c
  src/ga_core.c src/ga_crossover.c src/ga_de.c src/ga_deterministiccrowding.c
  src/ga_gradient.c src/ga_intrinsics.c src/ga_io.c src/ga_mutate.c
  src/ga_optim.c src/ga_qsort.c src/ga_randomsearch.c src/ga_rank.c
  src/ga_replace.c src/ga_sa.c src/ga_seed.c src/ga_select.c
  src/ga_similarity.c src/ga_simplex.c src/ga_stats.c src/ga_systematicsearch.c
  src/ga_tabu.c src/ga_utility.c
  util/avltree.c util/compatibility.c util/linkedlist.c util/log_util.c
  util/memory_chunks.c util/memory_util.c util/mt19937.c util/nn_util.c util/random_util.c
  util/table_util.c util/timer_util.c)
add_library(GAUL::gaul ALIAS gaul)
set_target_properties(gaul PROPERTIES VERSION ${PROJECT_VERSION} SOVERSION ${PROJECT_VERSION_MAJOR})
target_compile_features(gaul PUBLIC c_std_99)
target_include_directories(gaul PUBLIC
  "$<BUILD_INTERFACE:${generated}>"
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>"
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/util>"
  "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
if(WIN32)
  target_compile_definitions(gaul PRIVATE BUILDING_DLL PUBLIC WIN32 GAUL_CMAKE_CONFIG)
  if(MINGW)
    # Match the Windows DLL name and keep the GNU import library libgaul.dll.a.
    set_target_properties(gaul PROPERTIES PREFIX "")
  endif()
else()
  target_link_libraries(gaul PUBLIC m)
  if(GAUL_PTHREADS)
    find_package(Threads REQUIRED)
    target_link_libraries(gaul PUBLIC Threads::Threads)
  elseif(GAUL_OPENMP)
    find_package(OpenMP REQUIRED COMPONENTS C)
    target_link_libraries(gaul PUBLIC OpenMP::OpenMP_C)
  endif()
  if(GAUL_MPI)
    find_package(MPI REQUIRED COMPONENTS C)
    if(BUILD_TESTING AND GAUL_BUILD_EXAMPLES AND NOT MPIEXEC_EXECUTABLE)
      message(FATAL_ERROR "GAUL_MPI tests require an MPI launcher (MPIEXEC_EXECUTABLE)")
    endif()
    target_link_libraries(gaul PUBLIC MPI::MPI_C)
  endif()
  if(GAUL_SLANG)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SLANG REQUIRED IMPORTED_TARGET slang>=2.3.3)
    include(CheckCSourceCompiles)
    set(CMAKE_REQUIRED_LIBRARIES PkgConfig::SLANG)
    unset(GAUL_SLANG_LINKS CACHE)
    check_c_source_compiles("#include <slang.h>
      #if SLANG_VERSION < 20303
      #error S-Lang 2.3.3 required
      #endif
      int main(void) { return SLang_init_all(); }" GAUL_SLANG_LINKS)
    unset(CMAKE_REQUIRED_LIBRARIES)
    if(NOT GAUL_SLANG_LINKS)
      message(FATAL_ERROR "GAUL_SLANG requires slang.h and a linkable S-Lang >= 2.3.3")
    endif()
    target_link_libraries(gaul PUBLIC PkgConfig::SLANG)
  endif()
endif()

function(gaul_program name source)
  add_executable(${name} ${source})
  target_link_libraries(${name} PRIVATE GAUL::gaul)
endfunction()

option(GAUL_BUILD_BENCHMARKS "Build the sequential benchmark worker" OFF)
if(GAUL_BUILD_BENCHMARKS)
  add_subdirectory(benchmarks)
endif()

gaul_program(gaul_diagnostics tests/diagnostics.c)
if(GAUL_BUILD_EXAMPLES)
  enable_language(CXX)
  set(gaul_examples
    polynomial_ga polynomial_moga polynomial_simplex polynomial_sd polynomial_de
    polynomial_sa fitting fitting_simplex fitting_sd pingpong pingpong9 pingpong_tabu
    pingpong_tabu2 pingpong_sa wildfire wildfire_forked wildfire_loadbalancing goldberg1
    goldberg2 royalroad royalroad_bitstring royalroad_ss royalroad_mutation_prob_demo
    mitchell dejong list_sequence tree_expression onemax onemax_mt19937 pso_sphere pso_fit pso_hybrid all5s all5s_allele_ranges struggle struggle_mp struggle_mpi struggle_dc
    struggle_randomsearch struggle_systematicsearch struggle_forked struggle_threaded
    struggle2 struggle3 struggle4 struggle5 struggle5_forked struggle5_threaded
    struggle5_mp struggle5_mpi struggle_ss saveload nnevolve mixed)
  foreach(example IN LISTS gaul_examples)
    gaul_program(${example} examples/${example}.c)
  endforeach()
  gaul_program(struggle_cpp examples/struggle_cpp.cpp)
  target_compile_features(struggle_cpp PRIVATE cxx_std_11)
  list(APPEND gaul_examples struggle_cpp)
  add_library(chromostubs OBJECT examples/chromostubs.c)
  target_link_libraries(chromostubs PRIVATE GAUL::gaul)
endif()

if(BUILD_TESTING)
  find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
  foreach(test IN ITEMS bitstrings de ga io moga prng sd sd2 serialization simplex simplex2 slang utils)
    gaul_program(test_${test} tests/test_${test}.c)
  endforeach()
  add_test(NAME diagnostics COMMAND gaul_diagnostics)
  # Isolated comparison builds can substitute a different sorting algorithm.
  if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    gaul_program(rank_arrays tests/baseline/sort.c)
    add_test(NAME rank_arrays COMMAND Python3::Interpreter -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/baseline/check.py" cmake
      "$<TARGET_FILE:rank_arrays>" --sort-probe)
  endif()
  if(GAUL_PTHREADS OR GAUL_OPENMP OR GAUL_FORK)
    gaul_program(parallel_check tests/parallel_check.c)
    target_compile_features(parallel_check PRIVATE c_std_11)
    foreach(mode IN ITEMS PTHREADS OPENMP FORK)
      if(GAUL_${mode})
        string(TOLOWER "${mode}" backend)
        foreach(n IN ITEMS 1 2)
          add_test(NAME ${backend}_${n} COMMAND parallel_check ${backend} ${n})
          set_tests_properties(${backend}_${n} PROPERTIES TIMEOUT 20 LABELS parallel
            ENVIRONMENT "GA_NUM_THREADS=${n};GA_NUM_PROCESSES=${n}")
        endforeach()
      endif()
    endforeach()
  endif()
  if(GAUL_SLANG)
    set(slang_check --require-slang)
  endif()
  add_test(NAME regressions COMMAND Python3::Interpreter
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_tests.py"
    ${slang_check}
    --bin-dir "$<TARGET_FILE_DIR:test_ga>" --reports "${CMAKE_CURRENT_BINARY_DIR}/reports/$<CONFIG>")
  # Legacy callbacks can share mutable state. The parallel tests above set
  # their own team sizes and use an independent score for every entity.
  if(GAUL_OPENMP)
    set_tests_properties(regressions PROPERTIES ENVIRONMENT "OMP_NUM_THREADS=1")
  endif()
  add_test(NAME runner COMMAND Python3::Interpreter -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_runner.py")
  if(GAUL_BUILD_EXAMPLES)
    gaul_program(polynomial_bounds tests/polynomial_bounds.c)
    add_test(NAME polynomial_bounds COMMAND polynomial_bounds)
    gaul_program(chromostubs_check tests/chromostubs_check.c)
    target_link_libraries(chromostubs_check PRIVATE chromostubs)
    add_test(NAME chromostubs_check COMMAND chromostubs_check)
    foreach(example IN LISTS gaul_examples)
      set(example_args "")
      if(example MATCHES "_threaded$" AND NOT GAUL_PTHREADS)
        set(example_args --skip "POSIX threads disabled")
      elseif(example MATCHES "_forked$" AND NOT GAUL_FORK)
        set(example_args --skip "POSIX fork disabled")
      elseif(example STREQUAL "struggle_mpi" AND GAUL_MPI)
        set(example_args --mpi "${MPIEXEC_EXECUTABLE}" "${MPIEXEC_NUMPROC_FLAG}")
      endif()
      add_test(NAME ${example} COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_example.py" "$<TARGET_FILE:${example}>" ${example_args})
      set_tests_properties(${example} PROPERTIES LABELS examples SKIP_RETURN_CODE 77 TIMEOUT 60)
      if(example STREQUAL "struggle_mpi" AND GAUL_MPI)
        set_tests_properties(struggle_mpi PROPERTIES LABELS "examples;parallel" PROCESSORS 2)
      endif()
    endforeach()
    if(GAUL_OPENMP)
      set_tests_properties(${gaul_examples} PROPERTIES ENVIRONMENT "OMP_NUM_THREADS=1")
    endif()
  endif()
endif()

install(TARGETS gaul EXPORT GAULTargets
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(TARGETS gaul_diagnostics RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(UNIX)
  set_target_properties(gaul_diagnostics PROPERTIES INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")
endif()
install(FILES COPYING DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/GAUL)
install(FILES README.md INSTALL LatestChanges AUTHORS COPYING DESTINATION ${CMAKE_INSTALL_DOCDIR})
install(FILES docs/mt19937.md docs/prng-pilot.md docs/aco-api.md docs/pso-api.md
  docs/classic-examples.md docs/public-api.md DESTINATION ${CMAKE_INSTALL_DOCDIR}/docs)
install(FILES tests/README DESTINATION ${CMAKE_INSTALL_DOCDIR}/tests)
install(FILES examples/mitchell.c examples/dejong.c examples/list_sequence.c examples/tree_expression.c
  examples/onemax.c examples/onemax_mt19937.c examples/pso_sphere.c examples/pso_fit.c examples/pso_hybrid.c
  DESTINATION ${CMAKE_INSTALL_DOCDIR}/examples)
install(FILES cmake/Examples.cmake DESTINATION ${CMAKE_INSTALL_DOCDIR}/examples RENAME CMakeLists.txt)
install(FILES src/gaul.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(DIRECTORY src/gaul util/gaul DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
  FILES_MATCHING PATTERN "*.h" PATTERN "gaul_config*.h" EXCLUDE)
install(FILES "${generated}/gaul/gaul_config.h" DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/gaul)
if(WIN32)
  install(FILES util/gaul/gaul_config_win.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/gaul)
endif()
set(package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/GAUL")
configure_package_config_file(cmake/GAULConfig.cmake.in GAULConfig.cmake INSTALL_DESTINATION "${package_dir}")
write_basic_package_version_file(GAULConfigVersion.cmake COMPATIBILITY SameMinorVersion)
install(EXPORT GAULTargets NAMESPACE GAUL:: DESTINATION "${package_dir}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/GAULConfig.cmake"
              "${CMAKE_CURRENT_BINARY_DIR}/GAULConfigVersion.cmake" DESTINATION "${package_dir}")
