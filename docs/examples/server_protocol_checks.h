#pragma once
#include "server_payloads.h"
#include "conference_component.h"
#include <gloox/client.h>
#include <glooxd/router.h>
#include <glooxd/sm.h>
#include <stdexcept>

namespace tutorial
{
  inline void checkServerProtocols()
  {
    const auto check = [](bool valid)
    {
      if (!valid)
        throw std::runtime_error("server protocol example check failed");
    };
    gloox::Client client(gloox::JID("example@warface"), "example-only");
    int typedEvents = 0;
    {
      StateHandlers handlers(client, [&](const auto&, const auto&, const auto&) { ++typedEvents; });
      handlers.attach();
      gloox::Message message(gloox::Message::Chat, gloox::JID("warface"), "hi");
      message.setFrom(gloox::JID("alice@warface/desktop"));
      message.addExtension(new State(std::string("playing")));
      handlers.handleMessage(message, nullptr);
      gloox::Presence presence(gloox::Presence::Available, gloox::JID());
      presence.setFrom(gloox::JID("alice@warface/desktop"));
      presence.addExtension(new State(std::string("idle")));
      handlers.handlePresence(presence);
    }
    check(typedEvents == 2);

    gloox::LogSink log;
    glooxd::ConfigManager config(log);
    glooxd::Router router(config, log);
    glooxd::SM sessions(router, config, log, nullptr);
    int observations = 0;
    StateObserver observer(sessions, router,
                           [&](const auto& from, const auto& kind, const auto& mode)
                           {
                             check(from.full() == "alice@warface/desktop" && kind == "presence" &&
                                   mode == "playing");
                             ++observations;
                           });
    gloox::Tag presence("presence");
    presence.addAttribute("from", "alice@warface/desktop");
    presence.addChild(State(std::string("playing")).tag());
    check(presence.findTag(observer.filterString()) == &presence);
    check(!observer.handleTag(&presence) && observations == 1);

    class Rooms : public ConferenceEvents
    {
    public:
      void join(const gloox::JID& from, const gloox::JID& room, const std::string& nick) override
      {
        sender = from.full();
        roomName = room.full();
        nickname = nick;
        ++joins;
      }
      void leave(const gloox::JID&, const gloox::JID&) override
      {
        ++leaves;
      }
      void groupMessage(const gloox::JID&, const gloox::JID&, const std::string& body) override
      {
        text = body;
        ++messages;
      }
      int joins = 0, leaves = 0, messages = 0;
      std::string sender, roomName, nickname, text;
    } rooms;
    ConferenceComponent conference(router, config, log, rooms);
    auto join = std::make_unique<gloox::Tag>("presence");
    join->addAttribute("from", "alice@warface/desktop");
    join->addAttribute("to", "lobby@conference.warface/Alice");
    auto* x = new gloox::Tag(join.get(), "x");
    x->setXmlns(gloox::XMLNS_MUC);
    router.handleIncomingTag(join.release());
    router.run();
    check(rooms.joins == 1 && rooms.sender == "alice@warface/desktop" &&
          rooms.roomName == "lobby@conference.warface" && rooms.nickname == "Alice");
    gloox::Message message(gloox::Message::Groupchat, gloox::JID("lobby@conference.warface"),
                           "hello");
    message.setFrom(gloox::JID("alice@warface/desktop"));
    router.handleIncomingTag(message.tag());
    router.run();
    check(rooms.messages == 1 && rooms.text == "hello");
    auto leave = std::make_unique<gloox::Tag>("presence");
    leave->addAttribute("from", "alice@warface/desktop");
    leave->addAttribute("to", "lobby@conference.warface/Alice");
    leave->addAttribute("type", "unavailable");
    router.handleIncomingTag(leave.release());
    router.run();
    check(rooms.leaves == 1);
  }
} // namespace tutorial
