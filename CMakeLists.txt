cmake_minimum_required(VERSION 4.2)

project("camaya" LANGUAGES CXX)

find_package(OpenSSL REQUIRED)

include_directories("${CMAKE_CURRENT_SOURCE_DIR}include")

add_subdirectory("gloox")

add_subdirectory("glooxd")

add_subdirectory("simpleserver")