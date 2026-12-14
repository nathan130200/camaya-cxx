function(camaya_copy_runtime_dependencies target)
  if(NOT WIN32)
    return()
  endif()
  set(runtime_dirs "")
  if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
    set(runtime_dirs "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/$<IF:$<CONFIG:Debug>,debug/bin,bin>")
  endif()
  get_filename_component(compiler_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      $<TARGET_RUNTIME_DLLS:${target}> $<TARGET_FILE_DIR:${target}>
    COMMAND ${CMAKE_COMMAND}
      "-DCAMAYA_EXECUTABLE=$<TARGET_FILE:${target}>"
      "-DCAMAYA_DESTINATION=$<TARGET_FILE_DIR:${target}>"
      "-DCAMAYA_RUNTIME_DIRS=${runtime_dirs}"
      "-DCAMAYA_COMPILER_DIR=${compiler_dir}"
      -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/CopyRuntimeDependencies.cmake"
    COMMAND_EXPAND_LISTS
    VERBATIM)
endfunction()
