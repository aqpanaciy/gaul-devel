cmake_minimum_required(VERSION 3.20)
project(GAULSurvivalStudy LANGUAGES C CXX)
include(CTest)

# Expose the private survival routines in the study library only.
set(root "${CMAKE_CURRENT_SOURCE_DIR}/../..")
add_subdirectory("${root}" library EXCLUDE_FROM_ALL)
set_source_files_properties("${root}/src/ga_optim.c" TARGET_DIRECTORY gaul
  PROPERTIES HEADER_FILE_ONLY TRUE)
target_sources(gaul PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/probe.c")
add_executable(survival_study study.c policy.c evolution.c)
target_link_libraries(survival_study PRIVATE GAUL::gaul)
if(WIN32)
  add_custom_command(TARGET survival_study POST_BUILD COMMAND ${CMAKE_COMMAND} -E
    copy_if_different "$<TARGET_FILE:gaul>" "$<TARGET_FILE_DIR:survival_study>")
endif()
add_test(NAME survival_contract COMMAND survival_study)
set_tests_properties(survival_contract PROPERTIES ENVIRONMENT "OMP_NUM_THREADS=1")

add_test(NAME survival_replace_serial COMMAND survival_study replace)
set(backends serial)
if(GAUL_PTHREADS)
  list(APPEND backends pthreads)
endif()
if(GAUL_FORK)
  list(APPEND backends fork)
endif()
foreach(backend IN LISTS backends)
  foreach(scenario rescore best duplicates front evolve)
    set(name survival_${scenario}_${backend})
    add_test(NAME ${name} COMMAND survival_study ${scenario} ${backend})
    set_tests_properties(${name} PROPERTIES TIMEOUT 60 ENVIRONMENT
      "OMP_NUM_THREADS=1;GA_NUM_PROCESSES=2;GA_NUM_THREADS=2;GAUL_NUM_PROCESSES=2;GAUL_NUM_THREADS=2")
  endforeach()
endforeach()
if(GAUL_OPENMP)
  foreach(threads 2 4)
    foreach(scenario rescore best duplicates front evolve)
      add_test(NAME survival_${scenario}_openmp_${threads} COMMAND survival_study ${scenario} serial)
      set_tests_properties(survival_${scenario}_openmp_${threads} PROPERTIES
        ENVIRONMENT "OMP_NUM_THREADS=${threads};OMP_DYNAMIC=FALSE" TIMEOUT 60)
    endforeach()
  endforeach()
endif()
if(GAUL_MPI)
  find_package(MPI REQUIRED COMPONENTS C)
  foreach(backend mp mpi)
    add_test(NAME survival_evolve_${backend}
      COMMAND "${MPIEXEC_EXECUTABLE}" "${MPIEXEC_NUMPROC_FLAG}" 3 ${MPIEXEC_PREFLAGS}
              $<TARGET_FILE:survival_study> ${MPIEXEC_POSTFLAGS} evolve ${backend})
    set_tests_properties(survival_evolve_${backend} PROPERTIES PROCESSORS 3 TIMEOUT 90
      ENVIRONMENT "OMPI_MCA_rmaps_base_oversubscribe=1")
  endforeach()
endif()
