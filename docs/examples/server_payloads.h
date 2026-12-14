#pragma once

#include <gloox/clientbase.h>
#include <gloox/message.h>
#include <gloox/messagehandler.h>
#include <gloox/presence.h>
#include <gloox/presencehandler.h>
#include <gloox/stanzaextension.h>
#include <gloox/tag.h>
#include <glooxd/plugin.h>
#include <functional>
#include <memory>
#include <string>

namespace tutorial
{
  inline constexpr int StateType = gloox::ExtUser + 2;
  inline constexpr char StateNamespace[] = "urn:camaya:example:state:1";

  class State : public gloox::StanzaExtension
  {
  public:
    explicit State(std::string mode = "idle") : StanzaExtension(StateType), mode_(std::move(mode))
    {
      m_valid = mode_ == "idle" || mode_ == "playing";
    }
    explicit State(const gloox::Tag* tag) : StanzaExtension(StateType)
    {
      if (!tag || tag->name() != "state" || tag->xmlns() != StateNamespace ||
          !tag->children().empty())
        return;
      mode_ = tag->findAttribute("mode");
      m_valid = mode_ == "idle" || mode_ == "playing";
    }
    bool valid() const
    {
      return m_valid;
    }
    const std::string& mode() const
    {
      return mode_;
    }
    const std::string& filterString() const override
    {
      static const std::string filter = "/message/state[@xmlns='urn:camaya:example:state:1']"
                                        "|/presence/state[@xmlns='urn:camaya:example:state:1']";
      return filter;
    }
    gloox::StanzaExtension* newInstance(const gloox::Tag* tag) const override
    {
      return new State(tag);
    }
    gloox::StanzaExtension* clone() const override
    {
      return new State(*this);
    }
    gloox::Tag* tag() const override
    {
      if (!m_valid)
        return nullptr;
      auto result = std::make_unique<gloox::Tag>("state");
      result->setXmlns(StateNamespace);
      result->addAttribute("mode", mode_);
      return result.release();
    }

  private:
    std::string mode_;
  };

  using StateEvent = std::function<void(const gloox::JID&, const std::string&, const std::string&)>;

  // Client-side typed callbacks: the client factory attaches parsed State objects.
  class StateHandlers : public gloox::MessageHandler, public gloox::PresenceHandler
  {
  public:
    StateHandlers(gloox::ClientBase& client, StateEvent event)
        : client_(client), event_(std::move(event))
    {
    }
    StateHandlers(const StateHandlers&) = delete;
    StateHandlers& operator=(const StateHandlers&) = delete;
    ~StateHandlers() override
    {
      client_.removeMessageHandler(this);
      client_.removePresenceHandler(this);
      if (ownsPrototype_)
        client_.removeStanzaExtension(StateType);
    }
    void attach()
    {
      if (attached_)
        return;
      client_.registerStanzaExtension(new State());
      ownsPrototype_ = true;
      client_.registerMessageHandler(this);
      client_.registerPresenceHandler(this);
      attached_ = true;
    }
    void handleMessage(const gloox::Message& message, gloox::MessageSession*) override
    {
      if (message.subtype() == gloox::Message::Error)
        return;
      const auto* state = message.findExtension<State>(StateType);
      if (state && state->valid() && event_)
        event_(message.from(), "message", state->mode());
    }
    void handlePresence(const gloox::Presence& presence) override
    {
      if (presence.subtype() == gloox::Presence::Error ||
          presence.subtype() == gloox::Presence::Invalid)
        return;
      const auto* state = presence.findExtension<State>(StateType);
      if (state && state->valid() && event_)
        event_(presence.from(), "presence", state->mode());
    }

  private:
    gloox::ClientBase& client_;
    StateEvent event_;
    bool ownsPrototype_ = false;
    bool attached_ = false;
  };

  // Server-side observer: SM supplies borrowed XML, not typed client callbacks.
  // Register before MessageManager/PresenceManager and return false to preserve routing.
  class StateObserver : public glooxd::Plugin
  {
  public:
    StateObserver(glooxd::SM& sessions, glooxd::TagHandler& router, StateEvent event)
        : Plugin(sessions, router), event_(std::move(event))
    {
    }
    const std::string& filterString() const override
    {
      static const std::string filter =
          "/message[/message/state[@xmlns='urn:camaya:example:state:1']]"
          "|/presence[/presence/state[@xmlns='urn:camaya:example:state:1']]";
      return filter;
    }
    bool handleTag(const gloox::Tag* stanza) override
    {
      if (!stanza || (stanza->name() != "message" && stanza->name() != "presence"))
        return false;
      if (stanza->findAttribute("type") == "error")
        return false;
      const gloox::JID sender(stanza->findAttribute("from"));
      const State state(stanza->findChild("state", "xmlns", StateNamespace));
      if (sender && state.valid() && event_)
        event_(sender, stanza->name(), state.mode());
      return false; // Observe only; the normal manager still needs to process this stanza.
    }

  private:
    StateEvent event_;
  };
} // namespace tutorial
