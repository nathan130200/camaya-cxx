# Patched C++ code and fixes

This file describes the C++ repairs in this checkout. File references are
repository-relative. Build/test workflow and agent handoff are in `AGENTS.md`.

## Ownership, leaks, and exception safety

| Area | Problem | Repair |
| --- | --- | --- |
| STARTTLS | Feature and stream could delete the same connection, including during an unfinished handshake | Installed wrappers are stream-owned; features observe them and detach callbacks before connection destruction |
| STARTTLS setup | Synchronous callbacks could run before stream ownership/state were established | Install wrapper and handshake state before starting it; check initialization failure |
| Disconnect | Repeated notifications could enqueue one client for multiple deletes | Idempotent disconnect and deduplicated deferred deletion |
| C2S teardown | Obsolete-client ownership was inconsistent during shutdown | Remove obsolete entries from the active list, then delete the owning lists |
| OpenSSL | Uninitialized BIO pointers and partial initialization made destruction unsafe | Initialize pointers, unwind failed initialization, and make cleanup repeatable |
| OpenSSL reconnect | SSL/context/network-BIO resources were not consistently released | Release resources according to ownership before reinitialization |
| Certificate generation | X509/key objects leaked on success and failure paths | Scoped OpenSSL ownership and checked creation/signing/write results |
| Windows CRT boundary | Passing application `FILE*` objects to vcpkg OpenSSL terminated with `OPENSSL_Applink` | Use OpenSSL-owned BIO file I/O |
| PubSub item | Copy assignment shared a deleting payload pointer | Deep-copy assignment with self-assignment safety |
| Owning wrappers | Implicit copies could duplicate raw ownership | Disable copying of transport/TLS/compression owners |
| Replacement setters | Aliasing could delete the setter's own input; proxy handlers were not attached | Identity guards and replacement-handler attachment |
| Compression transport | Replacing a transport leaked the old owner | Detach and release the old transport |
| Accepted clients/features | Exceptions could strand ownership during construction/registration | Scoped ownership until registration succeeds |
| Feature list replacement | Old features leaked and allocation failure could leave weak ownership state | Prepare replacement before transfer, then release old features |

## Callbacks, synchronization, and shutdown

- IQ tracking entries are detached before one-shot callbacks, avoiding iterator reuse after unregistration. Scoped ownership handles tracker-owned handlers when callbacks throw.
- Event and log delivery use stable registration snapshots and cancellation records. Removing a registration during delivery prevents later delivery through it.
- Components remove configuration/routing registrations during destruction. Configuration notifications use snapshots and skip entries removed by earlier callbacks.
- Configuration interface operations use scoped locks, avoid callbacks while holding the interface-list lock, and snapshot interfaces for rebind.
- Session snapshots retain immutable presence objects through shared ownership. Lookup/update uses the session mutex, and replacing a conflicting session actually updates the map.
- Queue inspection/removal uses the same mutex as producers. Thread-control flags are atomic, and Router/SM shutdown wakes blocked dispatch.
- Mutex/semaphore internals use standard C++ synchronization on both platforms. Semaphore initial counts are respected; reference counts use `std::atomic`.
- Disconnect wrappers clean up before their final external notification. TCP failure callbacks return a saved error without subsequently reading their connection.
- SOCKS receive/ownership-transfer operations are serialized; duplicate disconnect cleanup is suppressed.
- The example has signal-driven normal shutdown and reports standard exceptions at its entry point.

## Networking, TLS, parsing, and portability

- Win64 socket handles use a pointer-sized carrier rather than truncating `SOCKET` into `int`; POSIX descriptors remain `int`.
- Winsock has one balanced process-lifetime owner. Address-resolution results and accepted descriptors are released on all reviewed failure paths.
- Listeners try address-family-specific sockets. POSIX sends suppress `SIGPIPE` where supported, handle interruption/zero progress, bound API integer sizes, and count actual bytes.
- High POSIX descriptors use `poll()` rather than overflowing `fd_set`; send timeout values use platform-correct representations.
- DNS SRV parsing uses resolver record parsing and response-length checks. An existing Linux-only string-concatenation compile error was repaired.
- Fragmented/short HTTP proxy headers are buffered and validated before fixed-offset operations. BOSH validates status-line length and numeric content length and avoids size-addition wraparound.
- OpenSSL hostname checks use the requested peer name. Common-name buffers are initialized; time conversion uses validated ASN.1 parsing and UTC conversion; timestamps are 64-bit.
- Obsolete temporary RSA/DH callbacks are replaced with OpenSSL-managed key exchange. Channel-binding buffers have the correct byte type and checked lengths/results.
- zlib streams are initialized completely; partial failures are unwound; buffers are scoped; return codes and no-progress conditions are handled; both directions follow the same synchronization policy.
- Compression is not advertised when disabled, and feature setup checks initialization results.
- SASL PLAIN slicing, DIGEST-MD5 mechanism advertisement, nonce-rejection return, and unsupported-mechanism handling were corrected.
- Optional LibIDN preparation reserves a terminator and checks allocation. ID construction uses a bounded suffix buffer instead of copying potentially unused bytes.

## Selected code excerpts

These excerpts show important ownership/API changes; see the named files for
the full implementations and surrounding error paths.

### Pending TLS feature teardown

`glooxd/featurestarttls.cpp`: the feature observes a stream-owned wrapper.

```cpp
FeatureSTARTTLS::~FeatureSTARTTLS()
{
  if (m_encryption)
    m_encryption->registerTLSHandler(0);
}
```

`glooxd/streambase.cpp`: detach feature callbacks before freeing the chain.

```cpp
gloox::util::clearList(m_features);
delete m_connection;
```

### OpenSSL cleanup

`gloox/tlsopensslbase.cpp`: SSL owns the attached internal BIO; the network BIO
is independently released. Initialization/failure paths use this cleanup.

```cpp
util::MutexGuard lock(m_mutex);
SSL_free(m_ssl);
BIO_free(m_nbio);
SSL_CTX_free(m_ctx);
m_ssl = 0;
m_ctx = 0;
m_ibio = 0;
m_nbio = 0;
m_recvBuffer.clear();
m_sendBuffer.clear();
m_secure = false;
m_valid = false;
```

### Deep-copy payload assignment

`gloox/pubsubitem.cpp`: construct the clone before swapping ownership.

```cpp
if (this != &item)
{
  Item copy(item);
  std::swap(m_payload, copy.m_payload);
  m_id.swap(copy.m_id);
}
```

### Callback-safe IQ tracking

`gloox/clientbase.cpp`: save tracking state, remove its map entry before
delivery, and scope deletion of tracker-owned handlers.

```cpp
const auto tracked = it_id->second;
m_iqIDHandlers.erase(it_id);
m_iqHandlerMapMutex.unlock();
std::unique_ptr<IqHandler> owned(tracked.del ? tracked.ih : nullptr);
tracked.ih->handleIqID(iq, tracked.context);
```

### Portable socket handles and retained presence data

`include/gloox/sockettypes.h` preserves Win64 handle width:

```cpp
#ifdef _WIN32
using SocketHandle = std::intptr_t;
#else
using SocketHandle = int;
#endif
```

`include/glooxd/sm.h` retains immutable presence snapshots across map updates:

```cpp
std::shared_ptr<const gloox::Tag> presence;
int priority = 0;
```
