# Run after project DLLs have been copied next to the executable.
list(APPEND CAMAYA_RUNTIME_DIRS "${CAMAYA_COMPILER_DIR}")
file(GET_RUNTIME_DEPENDENCIES
  EXECUTABLES "${CAMAYA_EXECUTABLE}"
  DIRECTORIES ${CAMAYA_RUNTIME_DIRS}
  RESOLVED_DEPENDENCIES_VAR dependencies
  UNRESOLVED_DEPENDENCIES_VAR missing
  PRE_EXCLUDE_REGEXES "api-ms-.*" "ext-ms-.*"
  POST_EXCLUDE_REGEXES ".*[/\\][Ww][Ii][Nn][Dd][Oo][Ww][Ss][/\\].*")
if(missing)
  message(FATAL_ERROR "Unresolved runtime dependencies: ${missing}")
endif()
foreach(dependency IN LISTS dependencies)
  get_filename_component(name "${dependency}" NAME)
  if(NOT dependency STREQUAL "${CAMAYA_DESTINATION}/${name}")
    file(COPY_FILE "${dependency}" "${CAMAYA_DESTINATION}/${name}" ONLY_IF_DIFFERENT)
  endif()
endforeach()
