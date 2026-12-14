# Agent handoff

## Project and user requirements

- This repository contains legacy gloox client/transport code, glooxd server code,
  and an application example. Preserve Windows/Linux compatibility and readable
  C++17 code; follow `.clang-format` (two spaces, no tabs, Allman braces).
- OpenSSL 3.x is the supported configuration. Windows validation uses vcpkg's
  OpenSSL 3.5.10; Linux validation used OpenSSL 3.5.5. Do not restore obsolete
  temporary RSA/DH callbacks or assume both platforms use the same patch version.
- `CAMAYA_ENABLE_ZLIB` and `CAMAYA_ENABLE_ASAN` default to `OFF`. Existing caches
  retain their values. CI enables compression explicitly to preserve coverage.
- Tests belong in separate executables under `tests/`, never in library sources.
  Documentation checks are a standalone project under `docs/examples/`.
- For tutorial/application protocol work, use existing public interfaces in
  application-side examples. Do not modify gloox/glooxd to make examples work.
  The framing tutorial and its examples were removed at the user's request.
- Keep personal usernames, PC names, and absolute workspace paths out of public
  documentation. Use repository-relative paths. The vcpkg toolchain path below
  is a user-requested generic dependency location, not a personal workspace path.
- Root README retains Copyright © 2002-2023 Jakob Schröter and the statement that
  gloox/glooxd are licensed under the GNU Affero General Public License v3.
  Do not add license notices to the guides under `docs/`.
- `ANALYSIS.md` contains only the patched/modified C++ code and fixes. Keep build
  workflow, validation history, project guidance, and agent handoff here instead.

## Layout and useful entry points

| Path | Responsibility |
| --- | --- |
| `gloox/`, `include/gloox/` | Client, XML parser, stanza extensions, connections, TLS/compression |
| `glooxd/`, `include/glooxd/` | C2S streams, session manager, router, plugins and stream features |
| `simpleserver/src/simpleserver.cpp` | Sample wiring, authentication stub, certificate filenames and listen/domain defaults |
| `cmake/` | Generated configuration, exported package, Windows runtime DLL deployment |
| `tests/` | Ownership, stream lifecycle, and compression regression executables |
| `docs/PROTOCOL_HANDLERS.md` | General client handlers and IQ extension mechanics |
| `docs/GLOOXD_PROTOCOLS.md` | Server payloads, observer/consumer plugins, typed payload reuse |
| `docs/GLOOXD_ROUTING.md` | Sender/session/component identity and `conference.warface` example |

## Build commands

Run from the repository root. Do not reuse a cache across toolchains/triplets.

Windows, using the configured vcpkg installation:

```powershell
cmake --preset windows-vcpkg
cmake --build --preset windows-debug --parallel 4
ctest --preset windows-debug
```

The preset uses `C:/vcpkg/scripts/buildsystems/vcpkg.cmake` and `x64-windows`.
Install `openssl:x64-windows`; install `zlib:x64-windows` only when enabling it.
To cover compression, configure with `-DCAMAYA_ENABLE_ZLIB=ON` explicitly.

Linux:

```sh
cmake --preset linux
cmake --build --preset linux --parallel 4
ctest --preset linux
```

Ubuntu prerequisites: `build-essential`, `cmake`, `libssl-dev`, and optionally
`zlib1g-dev`. Linux sanitizer build:

```sh
cmake -S . -B out/build/linux-asan -DCMAKE_BUILD_TYPE=Debug -DCAMAYA_ENABLE_ASAN=ON -DCAMAYA_ENABLE_ZLIB=ON
cmake --build out/build/linux-asan --parallel 4
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 ctest --test-dir out/build/linux-asan --output-on-failure
```

Use a separate Windows build directory with the same vcpkg toolchain/triplet and
`-DCAMAYA_ENABLE_ASAN=ON`. The build removes incompatible MSVC runtime checks
for ASan. ASan adds runtime/memory overhead; it is diagnostic instrumentation.
Windows ASan is not a complete leak census.

Documentation-only checks:

```powershell
cmake -S docs/examples -B out/build/docs-windows -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows
cmake --build out/build/docs-windows --config Debug --parallel 4
ctest --test-dir out/build/docs-windows -C Debug --output-on-failure
```

```sh
cmake -S docs/examples -B out/build/docs-linux -DCMAKE_BUILD_TYPE=Debug
cmake --build out/build/docs-linux --parallel 4
ctest --test-dir out/build/docs-linux --output-on-failure
```

## Build/configuration design

- CMake 3.21+, explicit source lists, shared libraries, target-specific settings,
  and public aliases `camaya::gloox` / `camaya::glooxd`; no Autoconf/Automake.
- CMake generates `camaya/config.h`; both libraries include it through the
  existing `gloox/config.h` wrapper. Do not hand-edit generated configuration.
- `BUILD_TESTING=OFF` omits core test targets. `CAMAYA_BUILD_SERVER=OFF` omits
  the sample server. Enabled zlib is required; disabled zlib is not advertised.
- `camaya_copy_runtime_dependencies()` deploys project/dependency DLLs for
  executables. Its script path is relative to the function definition so a
  standalone caller such as the docs example project works on Windows.
- Missing OpenSSL/zlib/ASan DLLs must be fixed in deployment, not hidden by a
  developer-specific PATH. An earlier test failure exposed this boundary.
- Package install supports `find_package(Camaya CONFIG REQUIRED)`. Install both
  Debug/Release for general multi-config consumption. A Debug-only installation
  was checked with a Debug-only consumer (`CMAKE_CONFIGURATION_TYPES=Debug`).

## Ownership and callback invariants

- `StreamBase` owns its installed connection chain. TLS/compression wrappers own
  their lower transport/backend. Features only observe installed wrappers.
- Detach pending feature callbacks while the wrapper is still alive. Never
  delete the wrapper from a handshake-result callback.
- C2S defers client destruction until callbacks return; disconnect/deletion
  requests must remain idempotent. Do not duplicate pointers in owning queues.
- Callback handlers are usually borrowed. Unregister before destroying them,
  and stop receive/worker activity before destroying dependent objects.
- Client tag/stanza callbacks borrow XML. SM plugins borrow their `const Tag*`.
  Component routing queues receive ownership of new `Tag*` trees. Copy values
  or clone rather than mixing those ownership contracts.
- Keep IQ one-shot tracking detached before callback invocation. `del=true` is
  ownership transfer for a one-shot heap handler, not a persistent/stack manager.
- Components do not own caller-created threads. Stop/join external workers;
  existing locks/atomics do not establish unrestricted thread-safe API use.
- Consumers must rebuild after the modernization: owners became noncopyable,
  Win64 socket handles are pointer-sized, and certificate timestamps are 64-bit.

## Protocol/API pitfalls for future agents

- Client extension registration does not install an SM plugin. SM matches XML
  directly and passes the selected tag, which may be a child if XPath is wrong.
  Select the outer IQ/message/presence to retain routing and request metadata.
- SM plugins are ordered; an observer returns `false` and belongs before the
  general manager. A consuming handler returns `true` after taking responsibility.
- Not every client-to-client message passes SM: full JIDs normally take C2S's
  user route. Read actual Router/StreamBase/C2S paths before proposing middleware.
- `from`/`to` describe logical endpoints, not sockets or the last C++ component.
  Normal StreamBase ingress stamps the bound JID; injected application tags may
  not share that provenance. The sample authentication provider accepts everything.
- Router `isLocal()` is a stub, not an authorization/domain-verification API.
- An internal `conference.warface` component needs both domain and user-route
  registrations for bare room and full room/nickname addresses. Do not bind it
  as a normal SM/C2S login domain merely to expose an internal service.
- `IQ(Tag*)`, `Message(Tag*)`, and `Presence(Tag*)` are private parsing constructors.
  Parse reusable payload extensions explicitly in plugins instead of modifying
  access or using casts/test macros. Use public constructors for outgoing stanzas.
- `StanzaExtensionFactory` and `glooxd::returnError()` are not suitable exported
  public DLL APIs for these examples on Windows. Use public payload constructors
  and typed outgoing IQ/Error serialization.
- Client tracked requests use `send(IQ&, IqHandler*, context, del)` in this
  checkout. Historical comments mentioning `trackID()` are not current API proof.
  `removeIDHandler()` cancels all IDs associated with that handler.
- Namespace/name validation, authentication, authorization, timeouts, quotas,
  and full MUC semantics belong to application protocol design. The conference
  example is an integration skeleton, not a certified MUC implementation.

## Validation record and remaining scope

As of 2026-12-14, modernization checks passed:

- Windows MSVC 2022/vcpkg x64-windows/OpenSSL 3.5.10/zlib 1.4:
  Debug and ASan core suites, 3/3 each.
- Windows Release libraries with tests/server/zlib disabled; CTest listed no tests.
- Debug install and an independent installed-package consumer configured/linked.
- Ubuntu 26.04 x86-64/WSL, GCC 15.2/CMake 4.2.3/OpenSSL 3.5.5/zlib 1.3.1:
  Debug and ASan+leak detection, 3/3 each; zlib-disabled core suites also 3/3.
- Linux normal/sanitized sample-server smoke runs accepted a localhost connection
  on port 5222 and exited with status 0 on SIGTERM. No leaks/errors were reported
  in those bounded sanitizer runs. Complete XMPP sessions were not exercised.
- Standalone docs examples were built/tested on Windows and Linux. Recheck after
  tutorial edits, especially Windows DLL export boundaries and router filters.
- Hosted CI definitions exist, but no hosted CI run was performed in this session.

The sample uses `127.0.0.1:5222`, client domain `warface`, and relative certificate
paths `server.key` / `server.crt`. It logs authentication details and accepts
credentials for demonstration; do not treat it as a production service.
Legacy warnings remain visible. GnuTLS, SChannel, mDNS, and optional LibIDN were
not enabled/runtime-tested. Protocol gaps include incomplete DIGEST-MD5 and
server-to-server/roster/subscription behavior. Resource limits are not universal.
Passing tests is not proof of all possible leaks, races, or interoperability.

## Repository workflow

Inspect status/diff and preserve user changes. Keep commits reviewable and
document what was checked and what remains unverified. Do not push unless asked.
No extra tests are required for prose-only edits, but changed executable tutorial
examples should compile/run separately on Windows and Linux when available.
Do not copy environment logs containing private paths into public Markdown.


Latest server-tutorial checks: Windows and Linux standalone examples each pass
1/1, including typed state callbacks, observer continuation, and in-memory
conference join/message/leave routing. No real MUC client session was tested.
