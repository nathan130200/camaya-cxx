cmake_minimum_required(VERSION 3.21)
project(CamayaDocumentationExamples LANGUAGES CXX)

# Standalone project; these files are never included in the production libraries.
set(BUILD_TESTING OFF CACHE BOOL "Build core tests" FORCE)
set(CAMAYA_BUILD_SERVER OFF CACHE BOOL "Build the example server" FORCE)
add_subdirectory(../.. camaya)
add_executable(camaya-doc-examples check_examples.cpp)
target_link_libraries(camaya-doc-examples PRIVATE camaya_options camaya::glooxd)
camaya_copy_runtime_dependencies(camaya-doc-examples)
enable_testing()
add_test(NAME documentation-examples COMMAND camaya-doc-examples)
