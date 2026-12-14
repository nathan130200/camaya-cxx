# Developer documentation

Read the [root README](../README.md) for build/run instructions and licensing.

| Guide | Scope |
| --- | --- |
| [Protocol handlers](PROTOCOL_HANDLERS.md) | Client tag, typed stanza, message/presence, IQ and extension basics |
| [Custom protocols in glooxd](GLOOXD_PROTOCOLS.md) | Server plugins, custom payloads, observer/consumer behavior, reusable stanza extensions |
| [Client identity and internal components](GLOOXD_ROUTING.md) | from/to, bound JIDs, component identity and conference.warface routing |

Complete application-side C++17 examples are under `examples/`. No library
implementation changes are needed. `ConferenceComponent` is an internal
MUC-style routing skeleton, not a complete MUC server.

## Build and check the examples

These are separate executable checks, never production-library sources.
Run from the repository root.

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

The checks use disconnected clients and an in-memory router. They cover
extension round trips, handler attachment/cleanup, typed message/presence state,
server observer continuation, Stats IQ handling, and room/nickname versus bare
room routing on `conference.warface`. They do not connect a real MUC client,
implement room membership/authorization, or certify protocol interoperability.
Compression remains optional and disabled by default.
