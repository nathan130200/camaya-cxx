# Implementing custom protocol handlers

For server-specific implementation, continue with
[Custom protocols in glooxd](GLOOXD_PROTOCOLS.md) and
[identity/internal component routing](GLOOXD_ROUTING.md). Those guides explain
why client extension/handler registration is not the server SM plugin pipeline.

The complete implementation used below is
[`examples/protocol_handlers.h`](examples/protocol_handlers.h). The
[documentation example project](README.md#checking-the-examples) compiles it
against this checkout. The example protocol is intentionally small: query a
server for a user count in `urn:camaya:example:stats:1`.

## 1. Choose the correct interface

| Incoming XML | Client-side interface | Registration |
| --- | --- | --- |
| A non-core top-level element in a custom namespace | `gloox::TagHandler` | `registerTagHandler(handler, element, namespace)` |
| `<message>` | `gloox::MessageHandler` | `registerMessageHandler(handler)` |
| Normal `<presence>` | `gloox::PresenceHandler` | `registerPresenceHandler(handler)` |
| Subscription presence | `gloox::SubscriptionHandler` | `registerSubscriptionHandler(handler)` |
| An incoming IQ get/set with a custom child | `gloox::IqHandler` and `gloox::StanzaExtension` | Register an extension prototype, then register the handler for its extension ID |
| A result/error replying to an outgoing IQ | `gloox::IqHandler::handleIqID()` | `send(request, handler, context, false)` |
| Server-side application protocol in glooxd | `glooxd::Plugin` | `SM::addPlugin(new YourPlugin(...))` |

There is no universal `StanzaHandler` callback to implement in this checkout.
Use the message, presence, subscription, and IQ interfaces for their respective
stanza types. A `StanzaExtension` represents the namespaced payload inside a
stanza; it is not itself the persistent service handling requests.

The client processes normal IQ/message/presence stanzas before raw custom-tag
dispatch. Registering a raw tag handler for `iq` is therefore not a replacement
for IQ extension registration. For a custom child inside `<message>`, register
a message extension and inspect it in `handleMessage()`.

## 2. Define the wire protocol before writing callbacks

Request:

```xml
<iq type='get' id='stats-1' to='warface'>
  <stats xmlns='urn:camaya:example:stats:1'/>
</iq>
```

Result:

```xml
<iq type='result' id='stats-1' from='warface' to='user@warface/desktop'>
  <stats xmlns='urn:camaya:example:stats:1'>
    <users>42</users>
  </stats>
</iq>
```

Specify the element name, namespace, request type, required attributes/children,
numeric ranges, authorization policy, error behavior, timeout, and response
sender policy. Here a get has no `users` value, while a successful result must
contain an unsigned 32-bit count. The constant `42` in the examples is a stub;
replace it with your application data source.

Match both name and namespace. An element named `stats` in another namespace
does not implement this protocol. Do not identify a protocol by string-searching
the serialized XML: prefixes, escaping, and attribute ordering may differ.

## 3. Handle arbitrary top-level tags

For a private top-level element such as:

```xml
<notice xmlns='urn:camaya:example:notice:1'>Maintenance soon</notice>
```

register the exact element and namespace:

```cpp
client.registerTagHandler(&handler, "notice", "urn:camaya:example:notice:1");
```

The signature is:

```cpp
void handleTag(gloox::Tag* tag) override;
```

Inside the callback, check the pointer, name, namespace, and required fields.
Use `findAttribute()`, `findChild()`, and `cdata()` rather than reparsing `xml()`.
For an emptiness check, use `.empty()`.

Client-delivered tags are **borrowed**. Do not delete them, retain their raw
pointers, or attach their children directly to a new owning tree. If work must
continue later, copy the relevant strings or keep your own clone:

```cpp
std::unique_ptr<gloox::Tag> retained(tag->clone());
```

Unregister before the handler dies:

```cpp
client.removeTagHandler(&handler, "notice", "urn:camaya:example:notice:1");
```

A standalone `gloox::Parser` can also deliver to `TagHandler`. Its ownership is
controlled by `Parser(handler, deleteRoot)`: default `true` deletes parsed roots
after delivery. Do not confuse that configurable parser behavior with the
client callback contract.

## 4. Handle typed stanzas

Implement the interface for the stanza type you need:

```cpp
void handleMessage(const gloox::Message& message,
                   gloox::MessageSession* session) override
{
  if (message.subtype() != gloox::Message::Chat)
    return;
  const std::string sender = message.from().full();
  const std::string text = message.body();
  // Hand copied data to application logic; do not retain &message.
}
```

Generic message registration receives messages from multiple peers; validate
the sender and subtype. A `MessageSession` registration narrows delivery to its
conversation. For presence, implement `handlePresence(const Presence&)`; for
subscription requests use `SubscriptionHandler` instead.

Register/remove the corresponding handler on the same event thread as delivery.
Do not assume callback-list mutation is universally safe in every legacy
dispatcher just because IQ/log/event lifetime defects were repaired. Defer
removing message/presence handlers until their current dispatch returns.

## 5. Implement a typed payload with StanzaExtension

Choose one application-wide extension identifier:

```cpp
inline constexpr int StatsType = gloox::ExtUser + 1;
```

Other custom extensions must use distinct IDs above `ExtUser`. Do not hard-code
the numeric value of `ExtUser` or let unrelated managers reuse `StatsType`.

`tutorial::Stats` implements five pieces:

1. A default constructor creates an empty request/prototype.
2. A value constructor creates an outgoing result.
3. A `const Tag*` constructor validates and copies an incoming payload.
4. `filterString()` returns `/iq/stats[@xmlns='urn:camaya:example:stats:1']`.
5. `newInstance()`, `tag()`, and `clone()` create independently owned objects.

`newInstance()` receives the matched **stats child**, not the whole IQ. The
example copies data and uses `std::from_chars` to reject invalid/overflowed
numbers. It exposes `valid()` because this base class has no public validity
getter. The handler checks validity explicitly; matching XPath does not mean
the payload is semantically valid.

`tag()` returns a new XML tree to its caller; `clone()` returns a new extension.
Use value fields or deep copies for owned data. Do not return a pointer into the
incoming borrowed tree. If your schema forbids additional/duplicate children,
validate those as well; the small stats example is not a general schema engine.

Register a prototype before connecting:

```cpp
client.registerStanzaExtension(new tutorial::Stats());
client.registerIqHandler(&handler, tutorial::StatsType);
```

The client owns the prototype. Each received stanza owns its parsed extension.
`findExtension<Stats>(StatsType)` returns a borrowed pointer valid with that
stanza. The template uses the type ID for its cast: IDs must uniquely identify
the actual concrete class.

## 6. Answer incoming IQ requests

Implement both IQ callbacks even if your service only answers requests:

```cpp
bool handleIq(const gloox::IQ& iq) override;
void handleIqID(const gloox::IQ& iq, int context) override;
```

In `handleIq()`:

1. Accept only request types you support, normally `Get` or `Set`.
2. Retrieve the registered extension and validate its payload.
3. Check the sender's permission before performing an operation.
4. Send exactly one result/error using the request ID.
5. Return `true` once you have handled the request, including an explicit error.

```cpp
gloox::IQ result(gloox::IQ::Result, iq.from(), iq.id());
result.addExtension(new tutorial::Stats(std::uint32_t{42}));
client.send(result);
return true;
```

`addExtension()` transfers extension ownership to the stanza. The response's
destination is the request's sender, and its ID must equal the request ID.

For an explicitly rejected request:

```cpp
gloox::IQ error(gloox::IQ::Error, iq.from(), iq.id());
error.addExtension(new gloox::Error(gloox::StanzaErrorTypeModify,
                                    gloox::StanzaErrorBadRequest));
client.send(error);
return true;
```

Returning `false` lets normal IQ dispatch try other handlers and eventually
produce its fallback error for an unhandled get/set. Returning `false` after
sending your own answer can create a second answer. Never answer an IQ result
with another result or turn an incoming error into an error loop.

## 7. Send requests and correlate replies

The implementation in this checkout exposes tracked send, not the historical
`trackID()` API referenced in some old comments:

```cpp
const std::string id = client.getID();
gloox::IQ request(gloox::IQ::Get, gloox::JID("warface"), id);
request.addExtension(new tutorial::Stats());
client.send(request, &handler, /*context=*/1, /*del=*/false);
```

Record pending request state **before** sending. Replies of type result/error
with that ID reach `handleIqID()` even when they have no extension. `context`
is local application state; it is not a field sent to the peer.

`del=false` borrows the handler. Use it for a persistent manager or a stack
object. `del=true` lets tracking delete a handler after its matching reply;
never pass a stack object, an independently owned manager, or `this` from such
a manager with `del=true`. Cancellation/disconnect lifetime still needs explicit
application design; tracked send is not a promise of a timeout callback.

Validate ID, expected sender, response type, and extension contents. The example
uses exact JID equality; protocols allowing bare-JID matching or an omitted
server `from` need a deliberately defined policy. A correlated ID alone does
not authenticate a sender. This core consumes the one-shot tracking entry
before your callback, so rejecting a response does not keep tracking active.

Use an event-loop timer to expire requests. This checkout exposes
`removeIDHandler(handler)`, which cancels **all** tracked IDs for that handler.
For independent per-request cancellation, use independently owned request
handlers or extend tracking with an explicit per-ID cancellation API. Ensure
timer callbacks cannot run after the manager is destroyed.

## 8. Manage handler lifetimes

`tutorial::ClientProtocol` demonstrates attachment, request state, and cleanup:

```cpp
gloox::Client client(gloox::JID("user@warface"), "password");
tutorial::ClientProtocol protocol(client); // client must outlive protocol
protocol.attach();
// Connect/configure TLS using your application's connection-listener policy.
// Once authenticated: protocol.requestStats(gloox::JID("warface"));
// Drive the client's receive/event loop. Stop it before destroying protocol.
```

The manager's destructor cancels tracking and removes IQ/message/tag handlers.
This example exclusively owns the Stats prototype registration and removes it
too. If several managers share an extension type, centralize prototype lifetime
instead of letting one manager remove the prototype out from under others.

Do not delete the client or an active connection chain from inside a callback.
Request disconnect, return, and let the owner release it after callbacks unwind.
For worker-thread work, copy payload values and post the completed response back
to the connection's event thread. Stop/join workers before destroying handlers.

## 9. Implement the same protocol in glooxd

The server uses `glooxd::Plugin` rather than client `IqHandler` registration:

```cpp
sessions.addPlugin(new tutorial::StatsPlugin(sessions, router));
```

`SM` owns the plugin and deletes it during teardown. It owns incoming stanza
trees too; a plugin's `const Tag*` is borrowed and must not be deleted.

**Select the outer IQ**, not just the payload:

```text
/iq[/iq/stats[@xmlns='urn:camaya:example:stats:1']]
```

`SM::handleTag()` calls `tag->findTag(filterString())` and passes the matched
tag to the plugin. `/iq/stats[...]` would pass only the child, losing the outer
`id`, `from`, `to`, and `type`. The executable example checks that the chosen
filter returns the outer IQ in this implementation's XPath subset.

`StatsPlugin` builds a new result tag, preserves the ID, swaps routing
addresses, and passes ownership through `m_router.handleIncomingTag()`.
Return `true` when consumed; return `false` only when another plugin should
handle it. The server's fallback handling is distinct from client IQ dispatch:
consume matched result/error replies without generating new errors, and use
explicit errors for unsupported requests to avoid reply loops.

`glooxd::TagHandler` is a routing interface: `handleIncomingTag(Tag*)` and
`handleOutgoingTag(Tag*)` transfer owned trees according to the component's
queue/routing contract. It is unrelated to the borrowed-client
`gloox::TagHandler::handleTag(Tag*)`. Do not use one interface's deletion rules
for the other.

## 10. Verification before integration

- Confirm matching namespace/name, valid/missing payload handling, and numeric bounds.
- Verify get/set/result/error behavior and one reply per request.
- Check unknown responders, duplicate IDs, cancellation, disconnect, and timeouts.
- Test handler destruction only after dispatch and worker activity have stopped.
- Test serialization using `Tag` construction, including escaping special characters.
- Run memory/lifetime checks with ASan and exercise your protocol with real peers.

The example checks cover compilation, selected ownership paths, extension
round-tripping, and routing-filter behavior. They do not establish authorization,
timeout scheduling, or full network interoperability for your application.
