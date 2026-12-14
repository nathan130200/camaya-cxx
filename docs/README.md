# Developer documentation

Start with the [root README](../README.md) for dependencies, builds, running the
sample server, licensing, and the tested platform matrix.

| Guide | Use it for |
| --- | --- |
| [Protocol handlers](PROTOCOL_HANDLERS.md) | Custom XML elements, typed message/presence stanzas, request/reply IQ protocols, and glooxd plugins |
| [XML framing](XML_FRAMING.md) | Application-side ConnectionDataHandler framing, length headers, partial reads, sends, EOF, and TLS placement |
| [Executable examples](examples/) | Complete C++17 implementations and independent checks for the tutorial code |

These guides describe the APIs in this checkout. Client-side `gloox` handlers
and server-side `glooxd` routing/plugin interfaces have different ownership
rules. Read those sections before connecting a callback to a live transport.

## Checking the examples

The documentation examples are a **separate CMake project**. They do not add
code to either production library or change the main project's test list.
Run from the repository root.

Windows:

```powershell
cmake -S docs/examples -B out/build/docs-windows -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows
cmake --build out/build/docs-windows --config Debug --parallel 4
ctest --test-dir out/build/docs-windows -C Debug --output-on-failure
```

Linux:

```sh
cmake -S docs/examples -B out/build/docs-linux -DCMAKE_BUILD_TYPE=Debug
cmake --build out/build/docs-linux --parallel 4
ctest --test-dir out/build/docs-linux --output-on-failure
```

Compression is disabled by default. These examples do not require it. Enable
compression explicitly with `-DCAMAYA_ENABLE_ZLIB=ON` when your application
and its peer actually negotiate it.

The check program creates a disconnected client, attaches/detaches handlers,
round-trips the custom extension, verifies the server-plugin XPath selects the
outer IQ, and checks fragmented/coalesced frame delivery. It does not log into
an XMPP server or certify full protocol interoperability.

The framing adapter is application-side example code: it uses the existing library interfaces and does not modify gloox/glooxd.
