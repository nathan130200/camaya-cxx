add_executable(simple-server
    src/main.cpp
    src/simpleserver.cpp
    src/simpleserver.h
)

target_compile_definitions(simple-server PRIVATE -DGLOOX_IMPORTS -DGLOOXD_IMPORTS)

target_link_libraries(simple-server PRIVATE gloox)

target_link_libraries(simple-server PRIVATE glooxd)

if(WIN32)
  add_custom_command(TARGET simple-server POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      $<TARGET_RUNTIME_DLLS:simple-server>
      $<TARGET_FILE_DIR:simple-server>
    COMMAND_EXPAND_LISTS
  )
endif()