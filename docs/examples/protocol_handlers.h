#pragma once

#include <gloox/clientbase.h>
#include <gloox/error.h>
#include <gloox/iqhandler.h>
#include <gloox/message.h>
#include <gloox/messagehandler.h>
#include <gloox/stanzaextension.h>
#include <gloox/taghandler.h>
#include <glooxd/glooxd.h>
#include <glooxd/plugin.h>
#include <glooxd/taghandler.h>

#include <charconv>
#include <cstdint>
#include <iostream>
#include <map>
#include <memory>
#include <string>

namespace tutorial
{
  inline constexpr int StatsType = gloox::ExtUser + 1;
  inline constexpr char StatsNamespace[] = "urn:camaya:example:stats:1";

  class Stats : public gloox::StanzaExtension
  {
  public:
    Stats() : StanzaExtension(StatsType)
    {
      m_valid = true;
    }

    explicit Stats(std::uint32_t users) : Stats()
    {
      users_ = users;
      hasUsers_ = true;
    }

    explicit Stats(const gloox::Tag* tag) : StanzaExtension(StatsType)
    {
      if (!tag || tag->name() != "stats" || tag->xmlns() != StatsNamespace)
        return;
      if (const auto* users = tag->findChild("users"))
      {
        const auto text = users->cdata();
        const auto result = std::from_chars(text.data(), text.data() + text.size(), users_);
        if (result.ec != std::errc{} || result.ptr != text.data() + text.size())
          return;
        hasUsers_ = true;
      }
      m_valid = true;
    }

    bool valid() const
    {
      return m_valid;
    }
    bool hasUsers() const
    {
      return hasUsers_;
    }
    std::uint32_t users() const
    {
      return users_;
    }

    const std::string& filterString() const override
    {
      static const std::string filter = "/iq/stats[@xmlns='urn:camaya:example:stats:1']";
      return filter;
    }

    gloox::StanzaExtension* newInstance(const gloox::Tag* tag) const override
    {
      return new Stats(tag);
    }

    gloox::Tag* tag() const override
    {
      if (!m_valid)
        return nullptr;
      auto result = std::make_unique<gloox::Tag>("stats");
      result->setXmlns(StatsNamespace);
      if (hasUsers_)
        new gloox::Tag(result.get(), "users", std::to_string(users_));
      return result.release();
    }

    gloox::StanzaExtension* clone() const override
    {
      return new Stats(*this);
    }

  private:
    std::uint32_t users_ = 0;
    bool hasUsers_ = false;
  };

  // ClientBase must outlive this object. Use one exclusive Stats registration.
  // Run registration, delivery, cancellation, and destruction on the same event thread.
  class ClientProtocol : public gloox::TagHandler,
                         public gloox::MessageHandler,
                         public gloox::IqHandler
  {
  public:
    explicit ClientProtocol(gloox::ClientBase& client) : client_(client) {}
    ClientProtocol(const ClientProtocol&) = delete;
    ClientProtocol& operator=(const ClientProtocol&) = delete;

    ~ClientProtocol() override
    {
      client_.removeIDHandler(this);
      client_.removeIqHandler(this, StatsType);
      client_.removeMessageHandler(this);
      client_.removeTagHandler(this, "notice", "urn:camaya:example:notice:1");
      if (ownsPrototype_)
        client_.removeStanzaExtension(StatsType);
    }

    void attach()
    {
      if (attached_)
        return;
      client_.registerStanzaExtension(new Stats());
      ownsPrototype_ = true;
      client_.registerIqHandler(this, StatsType);
      client_.registerMessageHandler(this);
      client_.registerTagHandler(this, "notice", "urn:camaya:example:notice:1");
      attached_ = true;
    }

    void handleTag(gloox::Tag* tag) override
    {
      if (!tag || tag->name() != "notice" || tag->xmlns() != "urn:camaya:example:notice:1")
        return;
      // Copy the data if a worker needs it after this callback returns.
      const std::string text = tag->cdata();
      std::cout << "Notice: " << text << '\n';
    }

    void handleMessage(const gloox::Message& message, gloox::MessageSession*) override
    {
      if (message.subtype() == gloox::Message::Chat)
        std::cout << "Chat from " << message.from().full() << ": " << message.body() << '\n';
    }

    bool handleIq(const gloox::IQ& iq) override
    {
      if (iq.subtype() != gloox::IQ::Get && iq.subtype() != gloox::IQ::Set)
        return false;
      const auto* stats = iq.findExtension<Stats>(StatsType);
      if (!stats)
        return false;
      if (!stats->valid() || stats->hasUsers())
      {
        gloox::IQ error(gloox::IQ::Error, iq.from(), iq.id());
        error.addExtension(
            new gloox::Error(gloox::StanzaErrorTypeModify, gloox::StanzaErrorBadRequest));
        client_.send(error);
        return true;
      }
      if (iq.subtype() != gloox::IQ::Get)
        return false;

      gloox::IQ reply(gloox::IQ::Result, iq.from(), iq.id());
      reply.addExtension(new Stats(std::uint32_t{42})); // Replace with your data source.
      client_.send(reply);
      return true;
    }

    std::string requestStats(const gloox::JID& peer)
    {
      const std::string id = client_.getID();
      pending_.emplace(id, peer.full());
      gloox::IQ request(gloox::IQ::Get, peer, id);
      request.addExtension(new Stats());
      // del=false: this is a borrowed, persistent manager, not a one-shot allocation.
      client_.send(request, this, 1, false);
      return id;
    }

    void handleIqID(const gloox::IQ& iq, int context) override
    {
      const auto entry = pending_.find(iq.id());
      if (context != 1 || entry == pending_.end())
        return;
      const bool expectedPeer = iq.from().full() == entry->second;
      pending_.erase(entry);
      if (!expectedPeer)
      {
        std::cerr << "Unexpected stats responder\n";
        return;
      }
      if (iq.subtype() == gloox::IQ::Error)
      {
        std::cerr << "Stats request failed\n";
        return;
      }
      const auto* stats = iq.findExtension<Stats>(StatsType);
      if (iq.subtype() != gloox::IQ::Result || !stats || !stats->valid() || !stats->hasUsers())
      {
        std::cerr << "Invalid stats result\n";
        return;
      }
      std::cout << "Users: " << stats->users() << '\n';
    }

    void cancelAll()
    {
      client_.removeIDHandler(this);
      pending_.clear();
    }

  private:
    gloox::ClientBase& client_;
    std::map<std::string, std::string> pending_;
    bool attached_ = false;
    bool ownsPrototype_ = false;
  };

  class StatsPlugin : public glooxd::Plugin
  {
  public:
    StatsPlugin(glooxd::SM& sessions, glooxd::TagHandler& router) : Plugin(sessions, router) {}

    const std::string& filterString() const override
    {
      // Select the OUTER iq, retaining id/from/type for the reply.
      static const std::string filter = "/iq[/iq/stats[@xmlns='urn:camaya:example:stats:1']]";
      return filter;
    }

    bool handleTag(const gloox::Tag* iq) override
    {
      if (!iq || iq->name() != "iq")
        return false;
      const auto type = iq->findAttribute("type");
      if (type == "result" || type == "error")
        return true; // Never generate another error in response to a reply.
      const Stats request(iq->findChild("stats", "xmlns", StatsNamespace));
      if (!iq->hasAttribute("id") || !request.valid() || request.hasUsers())
      {
        sendError(*iq, gloox::StanzaErrorBadRequest, gloox::StanzaErrorTypeModify);
        return true;
      }
      if (type != "get")
      {
        sendError(*iq, gloox::StanzaErrorFeatureNotImplemented, gloox::StanzaErrorTypeCancel);
        return true;
      }

      auto reply = std::make_unique<gloox::Tag>("iq");
      reply->addAttribute("type", "result");
      reply->addAttribute("id", iq->findAttribute("id"));
      reply->addAttribute("to", iq->findAttribute("from"));
      reply->addAttribute("from", iq->findAttribute("to"));
      reply->addChild(Stats(std::uint32_t{42}).tag());
      m_router.handleIncomingTag(reply.release()); // Router receives ownership.
      return true;
    }

  private:
    void sendError(const gloox::Tag& request, gloox::StanzaError condition,
                   gloox::StanzaErrorType type)
    {
      gloox::IQ error(gloox::IQ::Error, gloox::JID(request.findAttribute("from")),
                      request.findAttribute("id"));
      error.setFrom(gloox::JID(request.findAttribute("to")));
      error.addExtension(new gloox::Error(type, condition));
      m_router.handleIncomingTag(error.tag());
    }
  };
} // namespace tutorial
