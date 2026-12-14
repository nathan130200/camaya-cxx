add_executable(simple-server src/main.cpp src/simpleserver.cpp src/simpleserver.h)
target_link_libraries(simple-server PRIVATE camaya_options camaya::glooxd)
set_target_properties(simple-server PROPERTIES CXX_EXTENSIONS OFF)
camaya_copy_runtime_dependencies(simple-server)
