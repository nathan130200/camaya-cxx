# Client identity, components, and internal domain routing

## What from and to tell you

In a glooxd plugin, parse stanza attributes as JIDs:

```cpp
const gloox::JID sender(stanza->findAttribute("from"));
const gloox::JID destination(stanza->findAttribute("to"));
```

Example:

```xml
<iq from='alice@warface/desktop' to='warface' type='get' id='stats-1'>
  <stats xmlns='urn:camaya:example:stats:1'/>
</iq>
```

| Value | Meaning |
| --- | --- |
| `sender.username()` = `alice` | Account/localpart |
| `sender.server()` = `warface` | Domain |
| `sender.resource()` = `desktop` | Bound resource of this logical client session |
| `sender.bare()` = `alice@warface` | Account identity without selecting one resource |
| `sender.full()` = `alice@warface/desktop` | Logical endpoint to address a resource |
| `destination.full()` = `warface` | Domain service destination in this request |

Use full JIDs for resource-specific replies and room membership. Two clients
can share `alice@warface` while using different resources. Do not use an IP
address or TCP port as an account identity.

## Where the client identity comes from

On the normal C2S path, `StreamBase` holds the authenticated/bound JID in
`m_self`. Resource binding updates it, and application stanzas pass through
`stampTag()`, which writes that JID into `from` before routing.

Thus the usual path is:

```text
TCP / TLS -> StreamBase -> bound-JID sender stamping -> C2S -> Router -> handler
```

A normal bound client cannot choose another user's `from` simply by sending
that XML attribute through this path. However, a tag constructed directly by
application code and injected into the router has not necessarily gone through
that stamping step. Route attributes alone do not prove provenance for every
possible caller. Enforce real authentication through your provider and retain
application authorization/session context at trusted boundaries.

The included sample server accepts credentials for demonstration. Do not infer
production authentication guarantees from it. A resource string is selected
through binding; it is not a permanent or cryptographically authenticated
physical device identifier.

## A tag does not identify the socket or processing component

`Plugin::handleTag(const Tag*)` receives XML, not a `StreamBase*`, socket, or
connection pointer. `from` is the logical origin; `to` is the logical destination.
Neither says which C++ object just queued or dispatched the tag.

`ComponentBase::name()` identifies a component instance you own. The built-in
components use names such as `sm.glooxd` and `c2s.glooxd`. Passing through those
objects does not rewrite every stanza's `from` to their component name.
Class/callback context tells you which component is executing; an application
registry tells you which internal component owns a service domain.

If you need connection endpoint information, implement `ServerEventHandler`
and register it with `ConfigManager::registerServerEventHandler()`:

```cpp
void handleClientConnected(const gloox::JID jid,
                           const std::string localIP, int localPort,
                           const std::string remoteIP, int remotePort) override;
void handleClientDisconnected(const gloox::JID jid,
                              gloox::ConnectionError error,
                              gloox::StreamError streamError) override;
```

Maintain your own JID-to-endpoint metadata as needed and unregister the event
handler before destroying it. These events do not pass `StreamBase*`, and the
disconnect event is only promised for clients whose connected event was issued.
In this implementation the connected notification is emitted when stream
processing reaches `StateReallyDone`, not when the TCP socket is first accepted.
Do not assume a registry built from those events observes every transient socket.

`StreamBase::jid()` and `id()` are available when application code already has
that object; SM does not expose a public JID-to-`StreamBase*` lookup. Do not cast
a tag pointer to a stream or retain an unowned connection pointer past teardown.

## How the current router selects a handler

This is the checkout's actual routing behavior, not a claim of full XMPP routing
semantics:

| Destination | Current routing path |
| --- | --- |
| No valid `to` JID | Domain table, keyed by `from.server()` |
| Domain only, e.g. `warface` | Domain table, keyed by `to.server()` |
| Bare user/room JID, e.g. `alice@warface` | Domain table, keyed by `to.server()` |
| Full JID, e.g. `alice@warface/desktop` | User table, keyed by `to.server()` |

The domain handler's `handleIncomingTag()` is called for the domain-table path.
The user handler's `handleOutgoingTag()` is called for the full-JID path.
Those method names reflect routing mechanics; they do not universally mean
“untrusted client input” versus “trusted server output.”

The router's `isLocal()` is currently a stub returning true. Do not use it as a
complete domain-validation or remote-server policy. Missing routes use the
existing fallback behavior. Server-to-server functionality remains incomplete.

## Internal MUC-style domain: conference.warface

An application-owned internal service can use:

```text
warface                               client login domain
alice@warface/desktop                  connected user resource
conference.warface                    internal conference service
lobby@conference.warface               room
lobby@conference.warface/Alice          room occupant/nickname address
```

`conference.warface` is an **internal routing domain**, not necessarily a DNS
name or another listening socket. Clients connect/authenticate on `warface`,
then send room traffic to that destination. No separate TCP listener, hosts
entry, or external component handshake is required for this in-process example.

See the compilable application class in
[`examples/conference_component.h`](examples/conference_component.h). It derives
from `glooxd::ComponentBase` and delegates room operations to `ConferenceEvents`.
It does not modify gloox/glooxd or pretend to be a complete MUC implementation.

Construct it after the router/configuration and before processing traffic:

```cpp
glooxd::ConfigManager config(log);
glooxd::Router router(config, log);
ApplicationRooms rooms; // implements tutorial::ConferenceEvents
tutorial::ConferenceComponent conference(router, config, log, rooms);
// Construct the other components and bind the client login domain warface.
```

`ApplicationRooms` is your room service. It supplies membership, authorization,
nickname ownership, and the rest of the MUC behavior. Keep it and the router/
configuration alive longer than `conference`, and stop dispatch before teardown.

### Register both routing paths

`ComponentBase` automatically registers its name as a domain route. The example
then adds a user/full-JID route for the **same domain**:

```cpp
// Done by ComponentBase constructor for conference.warface:
router.registerDomain(this, "conference.warface", false);

// Added by ConferenceComponent for room/nickname full JIDs:
router.registerDomain(this, "conference.warface", true);
```

The first line is explanatory: do not duplicate it in your derived constructor.
The boolean is the router's table selector, not an authentication/trust flag.
Domain registration is keyed by the domain, not by each room JID.

The example forwards both `handleIncomingTag()` and `handleOutgoingTag()` into
its application dispatcher. Otherwise joins to `room@conference.warface/nick`
would take the user-table path and fail to reach a domain-only component.
`ComponentBase` removes registrations on destruction in this checkout.

Do **not** call `config.bindDomain("conference.warface", ...)` merely to expose
the internal conference service: that normal binding notifies SM/C2S and can
compete for the same routing-table entries. Bind the login domain `warface`
normally; register the conference component's dedicated routes directly.
Avoid duplicate registrations: the current tables use insertion, not a general
priority chain. Do not depend on constructor order to resolve route ownership.

### Follow one join and one room message

Join intent:

```xml
<presence from='alice@warface/desktop' to='lobby@conference.warface/Alice'>
  <x xmlns='http://jabber.org/protocol/muc'/>
</presence>
```

The full target selects the user-routing table for `conference.warface`, which
calls the component's `handleOutgoingTag()`. The example extracts:

```text
real sender: alice@warface/desktop
room:        lobby@conference.warface
nickname:    Alice
```

The nickname in `to.resource()` is not the authenticated user's resource.
The account resource remains `sender.resource() == desktop`.

Room message:

```xml
<message from='alice@warface/desktop' to='lobby@conference.warface' type='groupchat'>
  <body>Hello room</body>
</message>
```

The bare target selects the domain route and calls `handleIncomingTag()`.
Application room logic must verify that this full sender is a member and has
permission to speak. For fanout, send a new stanza to each member's real full
JID, using the room occupant identity as `from`:

```xml
<message from='lobby@conference.warface/Alice' to='bob@warface/desktop' type='groupchat'>
  <body>Hello room</body>
</message>
```

`ConferenceComponent::sendGroupMessage()` shows that serialization/routing step.
Its callers must already have checked nickname ownership and the recipient
list. The target `bob@warface/desktop` returns to warface's user/C2S route.

### What the example intentionally leaves to the room service

The component demonstrates addresses, routing, ownership, join/leave/message
dispatch, and outbound chat construction. A real MUC service additionally needs
join acceptance/rejection, occupant presence/rosters, self-presence status,
membership cleanup, nickname conflicts, affiliations/roles, IQ discovery and
configuration, history, private messages, limits, and your privacy policy.
Do not advertise full MUC compliance based on this example alone.

The example checks use an in-memory router and recording room callbacks. They
verify that full room/nickname JIDs and bare room JIDs reach the component and
that the actual sender, room, nickname, message and leave event are extracted.
They do not connect a real MUC client or implement room membership.
