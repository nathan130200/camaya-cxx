cmake_minimum_required(VERSION 4.2)

file(GLOB GLOOXD_SOURCES "*.cpp")

add_library(glooxd SHARED ${GLOOXD_SOURCES})

target_include_directories(glooxd PUBLIC "${PROJECT_SOURCE_DIR}/include/glooxd")

if(${OpenSSL_FOUND})
    target_compile_definitions(glooxd PUBLIC -DHAVE_OPENSSL)
    target_link_libraries(glooxd PUBLIC OpenSSL::SSL OpenSSL::Crypto)
endif()

target_link_libraries(glooxd PUBLIC gloox)

target_include_directories(glooxd PUBLIC "${PROJECT_SOURCE_DIR}/include")

target_compile_definitions(glooxd PUBLIC -DGLOOX_IMPORTS)