#pragma once

#include <gloox/message.h>
#include <glooxd/componentbase.h>
#include <memory>
#include <string>
#include <vector>

namespace tutorial
{
  // Application room logic supplies membership, authorization, roster and MUC semantics.
  struct ConferenceEvents
  {
    virtual ~ConferenceEvents() = default;
    virtual void join(const gloox::JID& sender, const gloox::JID& room,
                      const std::string& nick) = 0;
    virtual void leave(const gloox::JID& sender, const gloox::JID& room) = 0;
    virtual void groupMessage(const gloox::JID& sender, const gloox::JID& room,
                              const std::string& body) = 0;
  };

  // Internal, in-process component routing example; NOT a complete MUC implementation.
  class ConferenceComponent : public glooxd::ComponentBase
  {
  public:
    ConferenceComponent(glooxd::Router& router, glooxd::ConfigManager& config,
                        const gloox::LogSink& log, ConferenceEvents& events)
        : ComponentBase(router, config, gloox::JID("conference.warface"), log), events_(events)
    {
      // ComponentBase registered the domain route. Full room/nickname JIDs need this route too.
      m_router.registerDomain(this, name().server(), true);
    }
    void handleIncomingTag(gloox::Tag* tag) override
    {
      dispatch(std::unique_ptr<gloox::Tag>(tag));
    }
    void handleOutgoingTag(gloox::Tag* tag) override
    {
      dispatch(std::unique_ptr<gloox::Tag>(tag));
    }
    void handleDomainAdded(const std::string&) override {}
    void handleDomainRemoved(const std::string&) override {}
    void handleShutdown() override
    {
      running_ = false;
    }

    // Call only after application room logic verified membership, nickname ownership and recipients.
    void sendGroupMessage(const gloox::JID& room, const std::string& nick, const std::string& body,
                          const std::vector<gloox::JID>& recipients)
    {
      if (!running_ || room.server() != name().server() || room.username().empty() ||
          !room.resource().empty() || nick.empty())
        return;
      gloox::JID occupant(room);
      occupant.setResource(nick);
      for (const auto& recipient : recipients)
      {
        if (recipient.username().empty() || recipient.resource().empty())
          continue;
        gloox::Message message(gloox::Message::Groupchat, recipient, body);
        message.setFrom(occupant);
        m_router.handleIncomingTag(message.tag());
      }
    }

  private:
    void dispatch(std::unique_ptr<gloox::Tag> stanza)
    {
      if (!stanza || !running_)
        return;
      const gloox::JID sender(stanza->findAttribute("from"));
      const gloox::JID target(stanza->findAttribute("to"));
      if (!sender || sender.username().empty() || sender.resource().empty() ||
          target.server() != name().server() || target.username().empty())
        return;
      const gloox::JID room(target.bare());
      const auto type = stanza->findAttribute("type");
      if (stanza->name() == "presence")
      {
        if (type == "unavailable")
          events_.leave(sender, room);
        else if (type.empty() && !target.resource().empty() &&
                 stanza->findChild("x", "xmlns", gloox::XMLNS_MUC))
          events_.join(sender, room, target.resource());
      }
      else if (stanza->name() == "message" && type == "groupchat" && target.resource().empty())
      {
        if (const auto* body = stanza->findChild("body"))
          events_.groupMessage(sender, room, body->cdata());
      }
      // Production room logic also needs IQ discovery/errors and the rest of MUC negotiation.
    }
    ConferenceEvents& events_;
    bool running_ = true;
  };
} // namespace tutorial
