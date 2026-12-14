# Explicit sources keep build changes reviewable.
add_library(glooxd SHARED
  c2s.cpp
  certificategenerator.cpp
  configmanager.cpp
  connectioncompression.cpp
  discomanager.cpp
  featurecompression.cpp
  featureresourcebind.cpp
  featuresasl.cpp
  featuresession.cpp
  featurestarttls.cpp
  glooxd.cpp
  messagemanager.cpp
  presencemanager.cpp
  privatexmlstorage.cpp
  rostermanager.cpp
  router.cpp
  semafore.cpp
  sm.cpp
  streambase.cpp
  vcardmanager.cpp
)
add_library(camaya::glooxd ALIAS glooxd)
target_include_directories(glooxd PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include/glooxd>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/glooxd>
)
target_link_libraries(glooxd PRIVATE $<BUILD_INTERFACE:camaya_options> PUBLIC gloox)
target_compile_features(glooxd PUBLIC cxx_std_17)
target_compile_definitions(glooxd PRIVATE GLOOXD_EXPORTS
  INTERFACE $<$<PLATFORM_ID:Windows>:GLOOXD_IMPORTS>)
set_target_properties(glooxd PROPERTIES CXX_EXTENSIONS OFF)
install(TARGETS glooxd EXPORT CamayaTargets
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
