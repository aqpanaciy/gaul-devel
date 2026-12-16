# Build each installed API header in its own translation unit, in both languages.
set(api_headers
  gaul.h
  gaul/ga_bitstring.h gaul/ga_chromo.h gaul/ga_climbing.h gaul/ga_core.h
  gaul/ga_de.h gaul/ga_deterministiccrowding.h gaul/ga_gradient.h
  gaul/ga_intrinsics.h gaul/ga_optim.h gaul/ga_qsort.h gaul/ga_randomsearch.h
  gaul/ga_sa.h gaul/ga_search.h gaul/ga_similarity.h gaul/ga_simplex.h
  gaul/ga_systematicsearch.h gaul/ga_tabu.h
  gaul/avltree.h gaul/compatibility.h gaul/gaul_util.h gaul/linkedlist.h
  gaul/log_util.h gaul/memory_chunks.h gaul/memory_util.h gaul/mt19937.h
  gaul/nn_util.h gaul/random_util.h gaul/table_util.h gaul/timer_util.h)

set(forward "")
set(reverse "")
foreach(header IN LISTS api_headers)
  get_filename_component(stem "${header}" NAME_WE)
  set(line "#include <${header}>\n")
  string(APPEND forward "${line}")
  string(PREPEND reverse "${line}")
  foreach(ext IN ITEMS c cpp)
    set(unit "${CMAKE_CURRENT_BINARY_DIR}/include_${stem}.${ext}")
    file(CONFIGURE OUTPUT "${unit}" CONTENT "${line}${line}")
    list(APPEND header_sources "${unit}")
  endforeach()
endforeach()
foreach(order IN ITEMS forward reverse)
  set(unit "${CMAKE_CURRENT_BINARY_DIR}/include_${order}.c")
  file(CONFIGURE OUTPUT "${unit}" CONTENT "${${order}}")
  list(APPEND header_sources "${unit}")
endforeach()

# Keep live references to catch C++ name mangling, including when a utility
# header is included before the umbrella. Use the actual imported library.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/api.tsv")
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/api.tsv" api_rows)
list(REMOVE_AT api_rows 0)
set(references "")
foreach(row IN LISTS api_rows)
  string(REPLACE "\t" ";" fields "${row}")
  list(GET fields 0 symbol)
  list(GET fields 1 status)
  if(status MATCHES "^(internal|obsolete|platform)$")
    continue()
  endif()
  if(status MATCHES "^(mpi|slang)$")
    string(TOUPPER "${status}" feature)
    string(APPEND references "#ifdef HAVE_${feature}\n")
  endif()
  string(APPEND references "auto volatile ref_${symbol} = &${symbol};\n")
  if(status MATCHES "^(mpi|slang)$")
    string(APPEND references "#endif\n")
  endif()
endforeach()

add_library(standalone_headers OBJECT ${header_sources})
target_link_libraries(standalone_headers PRIVATE GAUL::gaul)
target_compile_features(standalone_headers PRIVATE cxx_std_11)
set(umbrella "#include <gaul.h>\n")
foreach(order IN ITEMS umbrella forward reverse)
  set(unit "${CMAKE_CURRENT_BINARY_DIR}/api_${order}.cpp")
  file(CONFIGURE OUTPUT "${unit}" CONTENT
    "${${order}}${references}int main() { return ref_ga_get_major_version() != GA_MAJOR_VERSION; }\n")
  add_executable(api_${order} "${unit}")
  target_compile_features(api_${order} PRIVATE cxx_std_11)
  target_link_libraries(api_${order} PRIVATE GAUL::gaul)
  add_dependencies(api_${order} consumer)
  add_test(NAME api_${order} COMMAND api_${order})
endforeach()
