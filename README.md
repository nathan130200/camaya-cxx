# Camaya: gloox and glooxd

Copyright © 2002-2023 Jakob Schröter.

gloox and glooxd are **licensed under the GNU Affero General Public License v3**.
The original copyright and license notices are retained in the source files.

C++17 shared libraries and an example server, built with CMake 3.21 or newer.
The supported dependency configuration is OpenSSL 3.x and optional zlib. Windows
validation uses MSVC 2022, the vcpkg `x64-windows` triplet, and OpenSSL 3.5.10.
Both libraries consume one CMake-generated feature header; Autoconf, Automake,
and hand-edited `config.h.win` / `config.h.unix` are not used.

## Windows

Install the dependencies into your existing vcpkg installation:

```powershell
C:/vcpkg/vcpkg.exe install openssl:x64-windows
cmake --preset windows-vcpkg
cmake --build --preset windows-debug
ctest --preset windows-debug
```

The preset uses `-DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake`.
To use another vcpkg directory or generator, configure a separate build directory:

```powershell
cmake -S . -B out/build/custom -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows
cmake --build out/build/custom --config Debug
ctest --test-dir out/build/custom -C Debug --output-on-failure
```

Executable build steps deploy project and dependency DLLs next to the executable,
including transitive OpenSSL and zlib DLLs. Tests do not require changing `PATH`.

## Linux

With a C++17 compiler, CMake, OpenSSL 3 development headers, and zlib development
headers installed (zlib is optional and disabled by default):

```sh
cmake --preset linux
cmake --build --preset linux --parallel
ctest --preset linux
```

For Ubuntu/Debian, the corresponding build packages are `build-essential`,
`cmake`, `libssl-dev`, and `zlib1g-dev`. The Linux CI job also enables
AddressSanitizer and leak detection. See `AGENTS.md` for which checks
actually ran locally; a CI workflow file is not a passed CI run.

## Running the example server

From the repository root after building:

```powershell
# Windows Debug
.\out\build\windows-vcpkg\simpleserver\Debug\simple-server.exe
```

```sh
# Linux Debug
./out/build/linux/simpleserver/simple-server
```

The example listens on `127.0.0.1:5222` and uses the XMPP domain `warface`.
These defaults are configured in `simpleserver/src/simpleserver.cpp`. For TLS,
provide `server.key` and `server.crt` in the process working directory. The
certificate provider currently returns those relative filenames; the server
does not automatically create them. A TCP-only smoke test can start without
them, but completing a TLS handshake requires valid credentials.

Press **Ctrl+C** for normal shutdown. The Linux server also handles `SIGTERM`.
The example accepts credentials for demonstration and logs authentication
details. Replace that behavior before using it with real accounts. Several
legacy XMPP server features remain incomplete; this is a development example.

## Build options

| Option | Default | Purpose |
| --- | --- | --- |
| `BUILD_TESTING` | `ON` | Build standalone executables from `tests/` and register them with CTest |
| `CAMAYA_BUILD_SERVER` | `ON` | Build the example server |
| `CAMAYA_ENABLE_ZLIB` | `OFF` | Require zlib and enable compression; `OFF` omits the feature |
| `CAMAYA_ENABLE_ASAN` | `OFF` | Enable AddressSanitizer for the libraries and executable targets |

Use separate build directories for different toolchains and sanitizer settings.
Never reuse an existing CMake cache with another toolchain or triplet.

```powershell
cmake -S . -B out/build/asan -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows -DCAMAYA_ENABLE_ASAN=ON
cmake --build out/build/asan --config Debug
ctest --test-dir out/build/asan -C Debug --output-on-failure
```

For a production-only build, configure with `-DBUILD_TESTING=OFF`. Test source
files are never compiled into either library.

For Linux sanitizer checks with leak detection:

```sh
cmake -S . -B out/build/linux-asan -DCMAKE_BUILD_TYPE=Debug -DCAMAYA_ENABLE_ASAN=ON
cmake --build out/build/linux-asan --parallel 4
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 ctest --test-dir out/build/linux-asan --output-on-failure
```

Compression is disabled by default. To enable it explicitly:

```powershell
# Windows, after installing zlib:x64-windows through vcpkg
cmake --preset windows-vcpkg -DCAMAYA_ENABLE_ZLIB=ON
```

```sh
# Linux, after installing zlib1g-dev
cmake --preset linux -DCAMAYA_ENABLE_ZLIB=ON
```

Existing CMake caches retain their selected option values. Pass
`-DCAMAYA_ENABLE_ZLIB=OFF` to disable compression in an existing build.
ASan is also disabled by default because instrumentation adds runtime and
memory overhead. Enable it for diagnostic builds; it detects memory errors
but does not fix them or establish complete protocol correctness.

## Tested configurations

| Platform | Toolchain and dependencies | Verified |
| --- | --- | --- |
| Windows x64 | MSVC 2022, vcpkg `x64-windows`, OpenSSL 3.5.10, zlib 1.4 | Debug and AddressSanitizer: 3/3 suites passed |
| Windows x64 | Same toolchain, tests/server/zlib disabled | Release libraries built; no test targets |
| Ubuntu 26.04 x86-64 under WSL | GCC 15.2, CMake 4.2.3, OpenSSL 3.5.5, zlib 1.3.1 | Debug and AddressSanitizer with leak detection: 3/3 suites passed |

Both Linux sample-server builds accepted a localhost TCP connection and exited
normally on `SIGTERM`. No sanitizer errors or leaks were reported in those
runs. This covers the tested scenarios, not every possible workload or a full
XMPP interoperability check. Hosted CI workflow files are provided separately;
local success does not imply a hosted CI run occurred.

## Main reliability changes

- Give the stream sole ownership of installed TLS/compression connection chains;
  prevent duplicate deletion during callbacks, pending handshakes, and disconnect.
- Release OpenSSL sessions, contexts, BIOs, generated certificates, and keys on
  reviewed failure paths. Use BIO file I/O across the Windows OpenSSL DLL boundary.
- Make callback registration changes safe during IQ, event, and log delivery;
  remove component registrations during teardown and retain presence snapshots.
- Give PubSub payload assignment deep-copy semantics and prohibit accidental
  copying of owning connection/backend wrappers.
- Preserve Win64 socket width; balance Winsock initialization; release resolver
  results and accepted sockets; handle POSIX SIGPIPE, high descriptors, and send progress.
- Validate reviewed HTTP/DNS parsing boundaries, repair compression initialization
  and progress handling, and use portable synchronization and 64-bit timestamps.
- Replace global build flags and missing Autoconf configuration with target-based
  CMake, generated feature detection, dependency deployment, and exported packages.

The separate suites in `tests/` exercise ownership/callbacks, stream lifecycle
including pending TLS teardown, and fragmented compression. See
`ANALYSIS.md` for the C++ fixes and `AGENTS.md` for validation and remaining limits.

## Installing and using the libraries

```sh
cmake --install out/build/linux --prefix /your/install/prefix
```

For a multi-configuration Windows build, also pass `--config Release` and use a
writable installation prefix. For a general multi-configuration installation, build and install both Debug and Release with matching dependency options. A Debug-only installation should be consumed by a Debug-only configuration. Consumers can use:

```cmake
find_package(Camaya 0.3 CONFIG REQUIRED)
target_link_libraries(my_application PRIVATE camaya::glooxd)
```

OpenSSL, zlib when enabled, and platform/thread dependencies are attached to
targets. The generated public configuration header is installed with the
library headers. Applications must deploy the corresponding dependency DLLs
when distributing a Windows installation.

## Source layout and ownership

- `gloox/` and `include/gloox/`: client, transport, TLS, and XMPP library.
- `glooxd/` and `include/glooxd/`: server components and stream features.
- `simpleserver/`: example application; it is not a complete production server.
- `tests/`: independent ownership, stream-lifecycle, and compression tests.
- `cmake/`: feature-header generation, package configuration, and runtime deployment.

`StreamBase` owns its connection chain. TLS and compression wrappers own their
underlying transport and backend; stream features only observe installed
wrappers. Callback handlers are generally borrowed: unregister them before
destruction. A connection owner must defer deletion until active receive/send
callbacks return. Disconnect requests are permitted inside callbacks.

Components do not own threads created by applications. Stop and join those
threads before destroying components or their configuration/router dependencies.
The new locks and atomics do not make arbitrary concurrent API calls safe.

All consumers must be rebuilt after this change: class layouts changed, Win64
socket handles are now pointer-sized, and certificate timestamps are 64-bit.
The existing source layout is retained to keep includes and downstream builds
recognizable. Changed C++ files use the checked-in `.clang-format` style.


## Developer tutorials and agent handoff

See [docs/README.md](docs/README.md) for application-side examples and their
standalone checks. No gloox/glooxd changes are required for the examples.

- [Protocol handlers](docs/PROTOCOL_HANDLERS.md): client callbacks, extensions, IQ requests/replies.
- [Custom glooxd protocols](docs/GLOOXD_PROTOCOLS.md): server payloads, message/presence observers, and IQ services.
- [Identity and components](docs/GLOOXD_ROUTING.md): from/to, bound clients, and conference.warface routing.
- [ANALYSIS.md](ANALYSIS.md): patched C++ code and fixes only.
- [AGENTS.md](AGENTS.md): build/test workflow, architectural pitfalls, validation record, and handoff for agents.
