# CAMAYA modernization and reliability report

Date: 2026-12-14
Repository: `camaya`
Branch: `fixes`
Baseline: `a7b0bf7` (`initial commit`)

## Scope and result

The original access-violation review has been expanded to ownership, leaks, exception safety, platform compatibility, build configuration, and maintainability. Changes target C++17, Windows and Linux, with OpenSSL 3.x and optional zlib. Windows validation used the existing vcpkg `x64-windows` installation and **OpenSSL 3.5.10**.

The existing production directory layout is retained. New build helpers live in `cmake/`; independent test programs live in `tests/`. Test sources are never compiled into the libraries. Changed C++ files use the checked-in two-space, spaces-only, Allman-brace `.clang-format` style.

This was a tree-wide search and focused source review followed by builds and tests. It is not a proof that all possible crashes or leaks have been eliminated. The original search inventory contained 327 C++ source/header files and approximately 60,000 lines; not every line or optional backend received exhaustive manual review.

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

Literal string comparisons were not mechanically replaced with `!compare()`: `std::string == ""` normally compares without creating a second `std::string`. `.empty()` expresses an emptiness check more clearly.

## CMake and dependency setup

- CMake 3.21+, C++17, explicit production source lists, target-specific settings, and namespaced targets.
- OpenSSL 3.x required. zlib required when `CAMAYA_ENABLE_ZLIB=ON`, omitted when `OFF`.
- One CMake-generated `camaya/config.h`, included through the existing `gloox/config.h` wrapper by both libraries. No Autoconf/Automake or hand-edited Windows/Unix feature files.
- Windows preset: `C:/vcpkg/scripts/buildsystems/vcpkg.cmake`, `x64-windows`. Linux preset does not hard-code the Windows toolchain path.
- Executable post-build deployment includes transitive OpenSSL/zlib DLLs and the diagnostic runtime when needed.
- Separate `BUILD_TESTING`, example-server, zlib, and AddressSanitizer options.
- Install rules include generated headers and an exported package supporting `find_package(Camaya CONFIG REQUIRED)` and `camaya::glooxd` / `camaya::gloox`.
- Windows/Linux CI definitions are included but have not been pushed or run in hosted CI.

## Validation

| Check | Result |
| --- | --- |
| MSVC Debug, vcpkg x64-windows, OpenSSL 3.5.10, zlib enabled | Libraries, sample server, and standalone tests built |
| Debug CTest | **3/3 suites passed** |
| Windows AddressSanitizer Debug | Libraries, sample server, and standalone tests built |
| AddressSanitizer CTest | **3/3 suites passed**, no sanitizer errors in those runs |
| Release production build, tests/server/zlib disabled | Both libraries built; CTest listed **0 tests** |
| Debug installation | Libraries, headers, generated configuration, and package installed |
| Separate installed-package consumer | Debug executable configured and linked using exported targets |
| Ubuntu 26.04 / GCC 15.2 / OpenSSL 3.5.5 / zlib 1.3.1 Debug | Both libraries, sample server, and tests built; **3/3 suites passed** |
| Linux AddressSanitizer with `detect_leaks=1:halt_on_error=1` | Both libraries, sample server, and tests built; **3/3 suites passed**, no sanitizer errors or leaks reported |
| Linux server run, Debug and sanitizer builds | Accepted a localhost TCP connection on port 5222; graceful SIGTERM shutdown returned **0** in both builds |

Tests cover payload-copy independence, noncopyable owners, handler unregistration, one-shot delivery, semaphore initial counts/wakeup, TLS cleanup/reinitialization, repeated disconnect/deferred cleanup, component teardown, missing compression transport, stream teardown during a pending TLS handshake, certificate generation, and fragmented compression round trips. The TLS test creates and removes its own temporary key/certificate without contacting a remote server.

Expanded tests exposed the runtime-DLL deployment error and the OpenSSL CRT/Applink problem; both were repaired before the passing results. A running ASan sample server temporarily locked its executable; relinking succeeded after it was closed.

The consumer check used a Debug-only installation and `CMAKE_CONFIGURATION_TYPES=Debug`. A general multi-configuration installation should include matching Debug and Release builds. Windows ASan is not a complete leak census. Hosted Linux CI has not run here; equivalent local Ubuntu sanitizer suites and server smoke tests did run with leak detection enabled and passed. Existing legacy compiler warnings remain visible.

## Compatibility and remaining limits

1. **Rebuild every consumer.** Class layouts changed; owners are noncopyable; Win64 socket carriers and certificate timestamps changed size. Do not mix old binaries/PDBs with the rebuilt libraries.
2. **Callback lifetimes remain a contract.** Handler pointers generally remain borrowed. Unregister before destruction, and defer deletion of active connection chains until callbacks unwind. Disconnect requests inside callbacks are supported. Arbitrary third-party handlers deleting active objects are not made universally safe.
3. **Caller-created worker threads require caller-managed shutdown.** Stop/join workers before destroying components and their dependencies. The synchronization repairs do not prove unrestricted concurrent use or freedom from every lock-order problem.
4. **Legacy protocol gaps remain.** The example accepts credentials for demonstration, DIGEST-MD5 remains incomplete, and server-to-server, roster/subscription, and plugin behavior remain partial. No complete XMPP interoperability certification was performed.
5. **Disabled backends are unverified.** GnuTLS, SChannel, mDNS, and optional LibIDN were not enabled or runtime-tested. The supported configuration in this change selects OpenSSL.
6. **Comprehensive per-client resource quotas remain a product decision.** XML queues, accumulated transport buffers, and decompressed content do not have universal application-specific limits.
7. **Linux validation has a defined scope.** Local Ubuntu 26.04 x86-64 builds and tests now pass with GCC 15.2, OpenSSL 3.5.5, and zlib 1.3.1. Debug and AddressSanitizer/leak-detection suites and server startup/shutdown smoke tests passed. This is not full XMPP interoperability certification or proof for every Linux distribution.

See `README.md` for build, testing, sanitizer, installation, and ownership instructions. Changes are recorded on `fixes`; see the Git history for the commit. No push is part of this work.


## Linux validation follow-up

After DNS configuration was repaired, the missing Ubuntu build prerequisites were installed. CMake 4.2.3 configured both builds directly from the `fixes` checkout; no production source changes were needed for this validation.

```sh
cmake --preset linux
cmake --build --preset linux --parallel 4
ctest --preset linux

cmake -S . -B out/build/linux-asan -DCMAKE_BUILD_TYPE=Debug -DCAMAYA_ENABLE_ASAN=ON
cmake --build out/build/linux-asan --parallel 4
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 ctest --test-dir out/build/linux-asan --output-on-failure
```

Both test runs passed 3/3 suites. For each sample-server executable, a bounded smoke run verified a local listener, one ordinary TCP connection, and graceful SIGTERM shutdown with status 0. The sanitizer run enabled leak detection. The smoke tests did not exercise complete TLS/SASL/XMPP client sessions. Legacy compiler warnings remain visible.

The agent's runtime-only gateway DNS override was removed after persistent global DNS settings were confirmed. Repository name resolution continued to work afterward. No permanent DNS configuration files were edited by the agent.


## Compression default

`CAMAYA_ENABLE_ZLIB` now defaults to `OFF`. Explicitly pass `-DCAMAYA_ENABLE_ZLIB=ON` for compression builds. CI enables it explicitly so compression coverage is retained; existing CMake caches keep their configured values.


## Developer documentation follow-up

Added `docs/README.md`, `docs/PROTOCOL_HANDLERS.md`, and `docs/XML_FRAMING.md`,
with independently compiled examples under `docs/examples/`. The guides cover
client tags, typed stanzas, IQ extension registration, tracked request/reply
handling, server plugins, ownership, and optional private XML framing.

The framing example defines two unsigned big-endian length fields, validates
sizes before allocation, and supports partial/coalesced TCP input. Framing is
an opt-in private protocol; standard XMPP transport behavior was not changed.
The guide distinguishes plaintext XML framing from framing outside TLS and
documents compression ordering and backpressure limits.

The standalone documentation example checks passed on Windows and Linux
(1/1 each). Core Linux tests with `CAMAYA_ENABLE_ZLIB=OFF` passed 3/3. A small
CMake runtime-helper path correction allows it to be called from the separate
documentation example project. CI keeps compression explicitly enabled even
though the library default is now disabled.

Machine-specific repository paths were removed from this report and from its
previous local commit. The new guides contain no PC username or absolute local
workspace path. The original copyright and license attribution remain in the
root README; no license notices were added to the guides.


## Application-side framing clarification

The framing guide now centers on an application-owned `ConnectionDataHandler`
adapter, using the existing `ConnectionBase` APIs. Receive callbacks buffer and
remove headers before passing XML to the application's handler; the application
sends XML through the adapter's `sendXml()` method. No gloox/glooxd implementation
changes were made for this clarification.

Separate Windows and Linux example checks passed (1/1 each), including receive
fragmentation/coalescing, outbound headers, reconnect reset, truncated EOF,
duplicate disconnect suppression, and detachment of the borrowed connection's
handler. The two-length codec remains a worked example of a peer-defined header;
`ConnectionDataHandler` itself does not impose a framing format.
