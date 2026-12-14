#pragma once
#include "application_framing.h"
#include <vector>
#include <stdexcept>

namespace tutorial
{
  inline void checkApplicationFraming()
  {
    class Wire : public gloox::ConnectionBase
    {
    public:
      Wire() : ConnectionBase(nullptr) {}
      gloox::ConnectionError connect() override
      {
        m_state = gloox::StateConnected;
        if (m_handler)
          m_handler->handleConnect(this);
        return gloox::ConnNoError;
      }
      bool send(const std::string& bytes) override
      {
        sent = bytes;
        return true;
      }
      gloox::ConnectionError recv(int) override
      {
        return gloox::ConnNoError;
      }
      gloox::ConnectionError receive() override
      {
        return recv(0);
      }
      void disconnect() override
      {
        m_state = gloox::StateDisconnected;
      }
      void getStatistics(long& in, long& out) override
      {
        in = out = 0;
      }
      gloox::ConnectionBase* newInstance() const override
      {
        return new Wire;
      }
      void incoming(const std::string& bytes)
      {
        if (m_handler)
          m_handler->handleReceivedData(this, bytes);
      }
      void eof()
      {
        disconnect();
        if (m_handler)
          m_handler->handleDisconnect(this, gloox::ConnStreamClosed);
      }
      std::string sent;
    } wire;

    class Consumer : public gloox::ConnectionDataHandler
    {
    public:
      void handleConnect(const gloox::ConnectionBase*) override
      {
        ++connects;
      }
      void handleReceivedData(const gloox::ConnectionBase*, const std::string& xml) override
      {
        messages.push_back(xml);
      }
      void handleDisconnect(const gloox::ConnectionBase*, gloox::ConnectionError error) override
      {
        ++disconnects;
        reason = error;
      }
      std::vector<std::string> messages;
      int connects = 0;
      int disconnects = 0;
      gloox::ConnectionError reason = gloox::ConnNoError;
    } consumer;

    const auto check = [](bool condition)
    {
      if (!condition)
        throw std::runtime_error("ConnectionDataHandler framing check failed");
    };
    const std::string xml = "<x/>";
    const auto record = encodeXml(xml);
    {
      ApplicationFraming bridge(wire, consumer);
      check(wire.connect() == gloox::ConnNoError && consumer.connects == 1);
      check(bridge.sendXml(xml) && wire.sent == record);
      wire.incoming(record.substr(0, 3));
      check(consumer.messages.empty());
      wire.incoming(record.substr(3) + record);
      check(consumer.messages == std::vector<std::string>({xml, xml}));
      wire.eof();
      check(consumer.disconnects == 1 && consumer.reason == gloox::ConnStreamClosed);
      wire.connect();
      wire.incoming(record.substr(0, 3));
      wire.eof();
      check(consumer.disconnects == 2 && consumer.reason == gloox::ConnIoError);
      wire.eof();
      check(consumer.disconnects == 2);
      wire.connect();
      wire.incoming(record);
      check(consumer.messages.size() == 3);
      bridge.close();
      check(consumer.disconnects == 3 && !bridge.sendXml(xml));
    }
    wire.incoming(record); // Destructor detached the handler.
    check(consumer.messages.size() == 3);
  }
} // namespace tutorial
