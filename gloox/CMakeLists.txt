# Explicit sources keep build changes reviewable.
add_library(gloox SHARED
  adhoc.cpp
  amp.cpp
  annotations.cpp
  atomicrefcount.cpp
  attention.cpp
  base64.cpp
  bookmarkstorage.cpp
  capabilities.cpp
  carbons.cpp
  chatstate.cpp
  chatstatefilter.cpp
  client.cpp
  clientbase.cpp
  component.cpp
  compressiondefault.cpp
  compressionzlib.cpp
  connectionbosh.cpp
  connectionhttpproxy.cpp
  connectionsocks5proxy.cpp
  connectiontcpbase.cpp
  connectiontcpclient.cpp
  connectiontcpserver.cpp
  connectiontls.cpp
  connectiontlsserver.cpp
  dataform.cpp
  dataformfield.cpp
  dataformfieldcontainer.cpp
  dataformitem.cpp
  dataformreported.cpp
  delayeddelivery.cpp
  disco.cpp
  dns.cpp
  error.cpp
  eventdispatcher.cpp
  featureneg.cpp
  flexoff.cpp
  forward.cpp
  gloox.cpp
  gpgencrypted.cpp
  gpgsigned.cpp
  inbandbytestream.cpp
  instantmucroom.cpp
  iodata.cpp
  iq.cpp
  jid.cpp
  jinglecontent.cpp
  jinglefiletransfer.cpp
  jingleiceudp.cpp
  jinglepluginfactory.cpp
  jinglesession.cpp
  jinglesessionmanager.cpp
  lastactivity.cpp
  linklocalclient.cpp
  linklocalmanager.cpp
  logsink.cpp
  md5.cpp
  message.cpp
  messageevent.cpp
  messageeventfilter.cpp
  messagefilter.cpp
  messagesession.cpp
  mucinvitationhandler.cpp
  mucmessagesession.cpp
  mucroom.cpp
  mutex.cpp
  nickname.cpp
  nonsaslauth.cpp
  oob.cpp
  parser.cpp
  prep.cpp
  presence.cpp
  privacyitem.cpp
  privacymanager.cpp
  privatexml.cpp
  pubsubevent.cpp
  pubsubitem.cpp
  pubsubmanager.cpp
  receipt.cpp
  registration.cpp
  rosteritem.cpp
  rostermanager.cpp
  search.cpp
  sha.cpp
  shim.cpp
  simanager.cpp
  siprofileft.cpp
  socks5bytestream.cpp
  socks5bytestreammanager.cpp
  socks5bytestreamserver.cpp
  softwareversion.cpp
  stanza.cpp
  stanzaextensionfactory.cpp
  subscription.cpp
  tag.cpp
  tlsdefault.cpp
  tlsgnutlsbase.cpp
  tlsgnutlsclient.cpp
  tlsgnutlsclientanon.cpp
  tlsgnutlsserveranon.cpp
  tlsopensslbase.cpp
  tlsopensslclient.cpp
  tlsopensslserver.cpp
  tlsschannel.cpp
  uniquemucroom.cpp
  util.cpp
  vcard.cpp
  vcardmanager.cpp
  vcardupdate.cpp
  xhtmlim.cpp
)
add_library(camaya::gloox ALIAS gloox)
target_include_directories(gloox PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include/gloox>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/gloox>
)
target_link_libraries(gloox PRIVATE $<BUILD_INTERFACE:camaya_options> PUBLIC OpenSSL::SSL OpenSSL::Crypto Threads::Threads)
target_compile_features(gloox PUBLIC cxx_std_17)
target_compile_definitions(gloox PRIVATE GLOOX_EXPORTS
  INTERFACE $<$<PLATFORM_ID:Windows>:GLOOX_IMPORTS>)
set_target_properties(gloox PROPERTIES CXX_EXTENSIONS OFF)
install(TARGETS gloox EXPORT CamayaTargets
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
target_include_directories(gloox PUBLIC
  $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/generated>)
if(ZLIB_FOUND AND CAMAYA_ENABLE_ZLIB)
  target_link_libraries(gloox PUBLIC ZLIB::ZLIB)
endif()
if(WIN32)
  target_link_libraries(gloox PRIVATE ws2_32 dnsapi secur32 crypt32)
else()
  if(CAMAYA_RESOLV_LIBRARY)
    target_link_libraries(gloox PRIVATE ${CAMAYA_RESOLV_LIBRARY})
  endif()
endif()
