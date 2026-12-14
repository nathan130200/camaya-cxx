# Custom protocols and payloads in glooxd

This guide is server-focused. The [general handler guide](PROTOCOL_HANDLERS.md)
explains the client interfaces; [identity and component routing](GLOOXD_ROUTING.md)
explains which client/service a server-side tag belongs to.

## The important difference from gloox

`gloox::ClientBase` parses core stanzas into `IQ`, `Message`, and `Presence`,
attaches registered `StanzaExtension` objects, then calls typed handlers.
`glooxd::SM` does not use that client pipeline: it matches plugins against XML
and calls `Plugin::handleTag(const Tag*)` with the matched tag.

| Need | Client-side gloox | Server-side glooxd |
| --- | --- | --- |
| Custom top-level XML | `TagHandler` | Plugin for traffic reaching SM, or an application component |
| Custom IQ request | Extension + `IqHandler` | Plugin selecting the outer IQ |
| Reply to an outgoing IQ | Tracked client `send()` + `handleIqID()` | Application-owned ID/context/timeout state |
| Custom message payload | Extension + `MessageHandler` | Plugin or component parsing the payload tag |
| Custom presence payload | Extension + `PresenceHandler` | Observer plugin before `PresenceManager`, if that traffic reaches SM |
| Reusable XML payload model | `StanzaExtension` factory registration | Explicitly construct the same extension from its child tag |
| Connection/socket identity | Connection/stream context | Not passed to SM plugins; use logical JIDs and application session context |

Registering a client `IqHandler` or extension prototype does not install a
server plugin. Likewise, `SM::addPlugin()` does not create client-side typed
callbacks. Choose the pipeline your application actually uses.

## Example protocol: custom state in messages and presence

```xml
<message from='alice@warface/desktop' to='warface' type='chat'>
  <body>Starting a match</body>
  <state xmlns='urn:camaya:example:state:1' mode='playing'/>
</message>

<presence from='alice@warface/desktop'>
  <state xmlns='urn:camaya:example:state:1' mode='idle'/>
</presence>
```

`examples/server_payloads.h` contains `State`, `StateHandlers`, and
`StateObserver`. `State` derives from `StanzaExtension` and represents the XML
payload. It has a type above `ExtUser`, validates the namespace and allowed
`mode`, copies values from borrowed XML, and serializes a new owning tree.
The example permits `idle` and `playing`; this is an application protocol,
not an existing standardized XMPP state extension.

On a client:

```cpp
tutorial::StateHandlers handlers(client,
    [](const gloox::JID& sender, const std::string& stanza, const std::string& mode)
    {
      // Copy/store application values; do not retain callback references.
    });
handlers.attach();
```

`attach()` registers one prototype plus message/presence handlers.
`handleMessage()` and `handlePresence()` retrieve `State` by its extension ID.
Use a shared application registry if several managers need that same ID;
the example assumes exclusive ownership of its prototype registration.

To send a payload, attach an independently allocated extension to a newly
constructed stanza:

```cpp
gloox::Message message(gloox::Message::Chat, gloox::JID("warface"), "Starting a match");
message.addExtension(new tutorial::State(std::string("playing")));
client.send(message);

gloox::Presence presence(gloox::Presence::Available, gloox::JID());
presence.addExtension(new tutorial::State(std::string("idle")));
client.send(presence);
```

An empty destination on this presence means normal broadcast intent. The
library manages its own normal client stream identity. A server-created
stanza, by contrast, needs an explicit authorized `from` before routing it.

## Server-side payload parsing

For a server plugin, explicitly construct the payload model:

```cpp
const gloox::JID sender(stanza->findAttribute("from"));
const tutorial::State state(stanza->findChild("state", "xmlns", tutorial::StateNamespace));
if (sender && state.valid())
{
  // Apply your application's authenticated-session and authorization policy.
  // Then process state.mode().
}
```

Do not attempt `gloox::IQ(tag)`, `Message(tag)`, or `Presence(tag)` on the
plugin's borrowed XML. Those parsing constructors are private to the client
pipeline in this checkout. Do not expose them through test macros, remove
`const`, or change the library to make this tutorial work. Reuse the payload's
public `const Tag*` constructor, or parse its fields directly in application code.

You can still construct outgoing typed stanzas through their public
constructors, call `addExtension()`, and route the owning result of `tag()`:

```cpp
gloox::Message outgoing(gloox::Message::Chat,
                        gloox::JID("alice@warface/desktop"), "Accepted");
outgoing.setFrom(gloox::JID("warface"));
outgoing.addExtension(new tutorial::State(std::string("playing")));
router.handleIncomingTag(outgoing.tag());
```

The router receives ownership of that new tag. Never pass the plugin's
incoming borrowed pointer directly into an owning routing queue.

## Match the outer stanza

`SM` passes the actual tag selected by `findTag()`. If your filter selects
`/message/state[...]`, your callback receives the state child and cannot read
the original stanza's routing attributes. Select the parent instead:

```text
/message[/message/state[@xmlns='urn:camaya:example:state:1']]
|/presence[/presence/state[@xmlns='urn:camaya:example:state:1']]
```

The compiled example checks that this filter returns the outer presence.
This checkout supports an XPath subset; verify complex filters against it
rather than assuming all XPath expressions are supported.

## Observing versus consuming: return value and plugin order

Plugins run in registration order until one returns `true`.

- An observer copies/validates the payload, emits an application event, and
  returns `false` so the normal manager can still process the stanza.
- A service implementing the requested operation sends its response and
  returns `true` to prevent duplicate processing/fallback errors.

Register a custom message/presence observer **before** the general managers:

```cpp
sessions.addPlugin(new tutorial::StateObserver(sessions, router, onState));
sessions.addPlugin(new glooxd::MessageManager(sessions, router));
sessions.addPlugin(new glooxd::PresenceManager(sessions, router, rosterProvider));
```

The full application also installs its other desired plugins. `SM` owns these
allocations. The observer's callback dependencies and providers must outlive
the plugins and their dispatch activity. `PresenceManager` needs an appropriate
provider in this implementation; a null provider does not implement broadcasts.

Returning `true` from a presence observer prevents normal presence distribution.
Registering it after a catch-all manager may mean it never runs. Returning
`false` without any later handler can reach SM's fallback error path. Preserve
the ordinary manager chain if the goal is only to inspect extra payloads.

## Which traffic actually reaches SM?

An SM plugin is not a universal ingress interceptor. The current router sends
full user JIDs to the user-routing handler, normally C2S, without passing
through the SM plugin chain. Server-domain destinations, missing destinations,
and bare-JID destinations follow the domain-routing path.

Consequently, a custom message addressed to `warface` can reach your SM service,
while a direct message to `bob@warface/desktop` normally goes to C2S for delivery.
If your application must observe every direct message, use an application
integration point that actually sees that traffic; merely adding an SM plugin
cannot provide that guarantee. Dedicated domains such as `conference.warface`
are another way to route a protocol into an application-owned component.

## IQ services in glooxd

`StatsPlugin` in `examples/protocol_handlers.h` is the server counterpart of
the custom Stats extension. It uses an outer-IQ filter, constructs `Stats`
explicitly, validates the request, and routes one response with the same ID.
Client-side prototype registration is unnecessary in this server path.

For malformed requests, send a typed error through public constructors rather
than using the internal `glooxd::returnError()` helper from an external Windows
DLL consumer; that helper is not exported in this checkout. The example's
private `sendError()` builds an `IQ(Error, requestSender, requestId)`, adds a
`gloox::Error`, and transfers `error.tag()` to the router.

For asynchronous work, copy ID, sender, destination, payload values, and
application authorization context. Return `true` once the service takes
responsibility. On completion, construct and route a new owning result/error
on the application event thread. Do not retain `const Tag*` across the callback.

SM has no equivalent of client tracked `send(request, handler, context)`.
For server-originated IQ requests, your application needs a pending-request
registry keyed by ID, expected responder checks, expiry/cancellation handling,
and a plugin/component that receives the replies. Consume matched result/error
stanzas without replying to them. Never reflect errors indefinitely.

## Raw tags, negotiation, and application protocols

A plugin can match a custom top-level element, but only if the router delivers
it to SM and the stream has reached the application-stanza phase. A custom
top-level element may be incompatible with ordinary XMPP peers; prefer a
namespaced child inside IQ/message/presence when extending those protocols.

Stream features (`StreamFeature`) are for negotiation such as authentication,
resource binding, or TLS setup. They have a stream parent and run before
normal application dispatch. Do not implement an ordinary chat/statistics
service as a stream feature just to obtain a pointer to the connection.

## Presence-specific rules

Normal presence, unavailable presence, probes, and subscription presence have
different meanings. Keep `subscribe`, `subscribed`, `unsubscribe`, and
`unsubscribed` on the subscription/roster path rather than treating them as
ordinary online-state updates. An application status field does not replace
resource binding, roster subscriptions, or transport disconnect state.

Store state per full JID when it belongs to one connected resource. Use the
bare JID only when deliberately aggregating an account's resources. Clean up
your application's state on disconnect; absence of a final custom payload is
not proof that the peer remains connected. A full JID can be reused on a later
session, so session-sensitive work needs an application generation/token too.

## Validation and ownership checklist

The standalone checks cover typed message/presence callbacks, payload parsing,
observer continuation (`false`), outer-stanza XPath matching, Stats IQ replies,
and internal conference-domain routing. They do not implement a full server.

For your protocol, define authentication/authorization, payload shape and
ranges, duplicate-request behavior, error replies, quotas, timeouts, and
disconnection cleanup. Keep XML pointers borrowed during callbacks; copy values
or clone only when needed. Use new owning trees for outbound routing. Stop
dispatch and workers before destroying handlers/components and their dependencies.
