cmake_minimum_required(VERSION 4.2)

file(GLOB GLOOX_SOURCES "*.cpp")

add_library(gloox SHARED ${GLOOX_SOURCES})

target_include_directories(gloox PUBLIC "${PROJECT_SOURCE_DIR}/include/gloox")

if(${OpenSSL_FOUND})
    target_compile_definitions(gloox PUBLIC -DHAVE_OPENSSL)
    target_link_libraries(gloox PUBLIC OpenSSL::SSL OpenSSL::Crypto)
endif()