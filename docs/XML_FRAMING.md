# Framing in an application's ConnectionDataHandler

This guide implements framing **in application code using the existing
`gloox::ConnectionDataHandler` interface**. No gloox/glooxd modifications are
required. Incoming `data` is a stream of bytes, not a promise of one XML stanza
per callback. Keep a per-connection receive state, strip the peer's length
header, and deliver the XML bytes to your application/parser.

The complete application-side adapter is
[`examples/application_framing.h`](examples/application_framing.h).
It implements all three callbacks: `handleReceivedData`, `handleConnect`, and
`handleDisconnect`. The byte codec in
[`examples/xml_frames.h`](examples/xml_frames.h) is an implementation detail
used by that adapter, not a replacement transport or a built-in gloox feature.

```text
receive: ConnectionBase -> ApplicationFraming::handleReceivedData(bytes)
                       -> buffer/check/remove header -> application handler(XML)
send:    application -> ApplicationFraming::sendXml(XML)
                    -> add header -> ConnectionBase::send(bytes)
```

`ConnectionDataHandler` does not prescribe header fields or byte order. Use the
format required by your peer. The eight-byte two-length layout below is only a
worked example for the original packet-size + XML-size requirement. Ordinary
XMPP uses streaming XML without that binary prefix; if your peer sends plain
XMPP, feed the raw callback bytes to a persistent parser instead.

## 1. Decide whether framing is actually needed

Use ordinary streaming XML when both endpoints already speak XMPP. Private
framing can be useful when embedding XML in another packet protocol, multiplexing
records with an existing transport, or using a peer that requires length headers.
It is a protocol change, not a fix for TCP splitting a stanza across reads.

Choose whether one frame carries a complete XML document/element, one complete
stanza, or an arbitrary chunk of a persistent XML stream. These are different
contracts. A complete TCP frame does not necessarily mean a complete XML stanza.
Document the choice on both sides, including stream opening/closing and resets.

## 2. Define the header precisely

This example uses a redundant two-length header to illustrate a packet-size
plus XML-size layout:

| Offset | Width | Field | Meaning |
| --- | --- | --- | --- |
| 0 | 4 bytes | `totalBytes` | Entire frame size, including this 8-byte header |
| 4 | 4 bytes | `xmlBytes` | Number of XML payload bytes, excluding the header |
| 8 | `xmlBytes` | payload | UTF-8 XML bytes, with no trailing NUL |

Both integers are **unsigned 32-bit, big endian**. For this format:

```text
totalBytes = 8 + xmlBytes
1 <= xmlBytes <= 1,048,576
```

The 1 MiB limit is an example policy, not an XMPP standard. Select and configure
a suitable bound for your application and apply the same meaning on both peers.
Zero-length records are rejected; define an explicit heartbeat record type if
your protocol needs one.

For the four ASCII bytes `<x/>`, the complete frame is:

```text
00 00 00 0C   00 00 00 04   3C 78 2F 3E
total = 12   XML = 4       <  x  /  >
```

For non-ASCII XML, count UTF-8 **bytes**, not characters or UTF-16 code units.
`std::string::size()` counts the bytes held by the string; it does not perform
encoding conversion or validate UTF-8. The length excludes any C-string terminator.

If your real peer defines only one length, use only that field. Two lengths
are not inherently safer or necessary; here the second is a consistency check.
If future header fields, flags, or versions are added, update the total-size
definition and validate them before using the payload.

## 3. Encode without relying on a C++ struct layout

Do not transmit `sizeof(Header)` bytes from a native struct. Padding, alignment,
native byte order, and `size_t` width differ across platforms. Do not reinterpret
an unaligned receive pointer as `uint32_t*` either.

The example encoder writes each integer explicitly:

```cpp
const std::string xml = "<x/>";
const std::string packet = tutorial::encodeXml(xml);
// Queue packet as binary data; send packet.size() bytes, not strlen(packet.c_str()).
```

`encodeXml()` checks the payload limit before narrowing to 32 bits and adding
the header. Invalid local input raises `std::length_error`; handle it at your
application boundary. Allocation can also fail. Framing does not eliminate the
need for exception-safe ownership or a resource policy.

Use `gloox::Tag` to build XML and serialize it with `xml()`. Do not interpolate
unescaped user strings into XML. The framing encoder works on already-encoded
payload bytes; it does not escape or parse them.

## 4. Decode incrementally

One TCP read may contain:

- only part of the header;
- a complete header and part of the XML;
- one complete frame and a prefix of the next;
- several complete frames.

`recv()` boundaries never define application messages. TLS record boundaries
do not define XML messages either.

Keep one `XmlFrames` object per connection:

```cpp
tutorial::XmlFrames frames;

// Called whenever the selected transport layer delivers more bytes:
const bool accepted = frames.feed(bytes, [&](std::string xml)
{
  // Validate/parse this owned payload, or queue it within a bounded application queue.
});
if (!accepted)
{
  // Request connection shutdown and return; do not delete an active connection here.
}
```

The decoder accumulates exactly eight header bytes, reads the fields without
unaligned casts, checks the payload limit, checks `totalBytes >= 8`, and checks
`totalBytes - 8 == xmlBytes`. Only then does it reserve payload memory.

It appends only the remaining payload bytes. When the record is complete, it
moves the XML string to the callback, resets its record state, and continues
processing any remaining input. It does not require shifting an ever-growing
receive buffer after every record.

An invalid header permanently fails that decoder. Close the connection rather
than scanning arbitrary binary/XML bytes for a guessed resynchronization point.
Create fresh decoder state for a new connection. If your transport needs recovery,
design a versioned/magic/checksummed record protocol explicitly.

The example is single-threaded and does not support reentrant `feed()` calls.
Keep the decoder and transport alive until delivery returns. Do not store the
input `string_view`; its source may disappear after the read callback. The
delivered `std::string` owns its data and can be moved into an application queue.

## 5. Feed XML at the correct semantic boundary

For **chunks of an XMPP stream**, feed the payloads into one persistent parser:

```cpp
gloox::Parser parser(&tagHandler); // default: parsed roots are deleted after delivery
bool parseFailed = false;

frames.feed(bytes, [&](std::string xml)
{
  if (parseFailed)
    return;
  const int position = parser.feed(xml);
  if (position >= 0)
    parseFailed = true;
});
// If parseFailed, request shutdown after returning from delivery.
```

`Parser::feed()` takes a mutable `std::string&` and returns `-1` for accepted
input; a nonnegative value reports an error position. Accepted input may still
be incomplete XML. Do not reset the parser for every TCP read or arbitrary
framed chunk. Preserve stream namespace/state and follow explicit stream-reset
boundaries such as those established by TLS/SASL negotiation.

For **one complete standalone XML document per frame**, use an appropriate
document-validation path and require exactly one allowed root with no trailing
unconsumed data. A successful streaming `feed()` call alone does not prove that
contract. Validate namespace, schema/required fields, and authorization separately.

## 6. Place framing consistently relative to TLS and compression

If the header describes plaintext XML and must be protected by TLS:

```text
outbound: XML -> optional compression policy -> framing -> TLS -> TCP
inbound:  TCP -> TLS -> framing -> optional decompression policy -> XML parser
```

Be precise about the optional compression policy: if you compress before
framing, the wire length counts compressed bytes, not original XML bytes.
Rename/document the field accordingly and bound decompressed output separately.
If lengths must count raw XML bytes, place framing before compression instead
and mirror that order on receive. Every enabled stage must have an inverse.

The tutorial encoder/decoder are for **uncompressed XML payloads**. Do not apply
their `xmlBytes` interpretation to compressed or encrypted bytes without defining
a different record contract.

If framing wraps TLS records outside encryption, the header remains visible,
and the length counts TLS bytes rather than XML. That is another private
transport format. Both peers must unwrap the frames before feeding TLS.

Important implementation detail: `ClientBase` has its own TLS/compression
pipeline above its `ConnectionBase`. Merely replacing `m_connection` with a
framing wrapper can therefore put framing around ciphertext, not around XML.
Read `ClientBase::handleCompressedData()` / `handleEncryptedData()` before
choosing the integration point. A separately managed `ConnectionTLS` chain and
a client's built-in STARTTLS negotiation must not both encrypt the same stream.
Do not bypass negotiation/state handling just to insert a length header.

## 7. Wire the application-side handler to a connection

Create the transport and your receiving application handler first, then the
adapter. Both borrowed objects must outlive the adapter:

```cpp
gloox::LogSink log;
gloox::ConnectionTCPClient connection(log, "127.0.0.1", 5222);
MyApplicationHandler application; // implements gloox::ConnectionDataHandler
tutorial::ApplicationFraming framing(connection, application);

if (connection.connect() == gloox::ConnNoError)
{
  framing.sendXml("<x/>");
  connection.recv(10000); // drive this repeatedly in your event loop
}
// Stop receive/worker activity before destruction. No network is used by example checks.
```

This snippet requires `gloox/connectiontcpclient.h`, `gloox/logsink.h`, and
`application_framing.h`. Replace `MyApplicationHandler` with your own class.
Use the sample peer address only when that peer actually expects your headers.

The adapter registers itself as the lower connection's **sole data handler**.
`handleConnect()` resets decoder state; `handleReceivedData()` accumulates
partial records and forwards complete payloads to the application handler.
`handleDisconnect()` translates truncated-frame EOF into `ConnIoError`.
The destructor unregisters itself; it does not delete the borrowed connection
or application handler. Do not replace that registration while the adapter is
active, and do not destroy the adapter from one of its callbacks.

The receiving application can own a persistent `gloox::Parser` and feed the
delivered XML in its own `handleReceivedData()`. Parser/tag callback ownership
is described in the handler guide. The adapter itself does not parse XML.

**All outbound XML must go through `framing.sendXml()`**. Registering a receive
handler alone does not intercept sends. Calling `connection.send(xml)` directly
bypasses the header. The adapter returns `false` for disconnected, oversized,
or empty local sends; it does not turn allocation failure into a network event.

The adapter forwards the lower connection pointer in application callbacks.
It guards duplicate close notifications, suppresses further delivery after a
close request, and resets its decoder on a new connect notification. For an
already-accepted connection that is connected before registration, explicitly
initialize the adapter with `handleConnect(&connection)` at the appropriate
application boundary; registration itself does not synthesize that event.

This example is intended for an application that drives the connection directly.
It is not a transparent adapter for `ClientBase::send()`: the client owns its
outbound pipeline, so installing a data handler alone cannot frame those sends.
If integrating with that client, implement the bridge/wrapper in **your own
application project** using its existing connection APIs, with the correct TLS
placement, rather than changing gloox. Never replace an active client's handler
behind its back. Standard XMPP does not need a binary framing bridge at all.

## 8. Handle sends, EOF, limits, and timeouts

Socket `send()` can accept fewer bytes than requested. Maintain a transmit
offset and retry the remaining bytes according to blocking/nonblocking API
rules. Do not rebuild/re-prefix a partially sent packet on retry. Serialize
writers or queue complete packets so their bytes cannot interleave. When using
an existing connection abstraction, understand whether `send()` sends all data
or only queues it; `true` never proves the remote peer parsed the record.

On orderly EOF, call `completeAtEof()`. A partial header or body is a truncated
record, not a valid empty message. TLS shutdown and application stream closing
are distinct from the TCP transport reaching EOF.

In addition to the per-record length bound, define per-connection and global
queue limits, limits on concurrent clients, maximum XML nesting/complexity,
decompression bounds when enabled, and deadlines for incomplete records. Stop
reading or disconnect according to your backpressure policy. Framing alone is
not a defense against slow incomplete input or unbounded application queues.

## 9. Checks to add for your final transport

The executable example checks ordinary records delivered one byte at a time,
multiple records coalesced into one input, round-trip identity, and incomplete
header EOF. Extend your application's tests to cover every header split, body
split, reconnect/reset, exact configured limits, error propagation, concurrent
writer serialization, and the actual TLS/compression ordering you deploy.

Run diagnostic builds with ASan. On Linux, enable leak detection as documented
in the root README. Include real-peer interoperability checks before treating a
private framing format as compatible with any existing service.
