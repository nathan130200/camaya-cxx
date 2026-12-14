#pragma once

#include "xml_frames.h"
#include <gloox/connectionbase.h>
#include <gloox/connectiondatahandler.h>

namespace tutorial
{
  // Application-owned bridge. Both the lower connection and upper handler outlive it.
  // All operations run on the connection's event thread; do not destroy it in callbacks.
  class ApplicationFraming : public gloox::ConnectionDataHandler
  {
  public:
    ApplicationFraming(gloox::ConnectionBase& connection, gloox::ConnectionDataHandler& application)
        : connection_(connection), application_(application)
    {
      connection_.registerConnectionDataHandler(this);
    }

    ApplicationFraming(const ApplicationFraming&) = delete;
    ApplicationFraming& operator=(const ApplicationFraming&) = delete;

    ~ApplicationFraming() override
    {
      connection_.registerConnectionDataHandler(nullptr);
    }

    bool sendXml(const std::string& xml)
    {
      if (closing_ || connection_.state() != gloox::StateConnected || xml.empty() ||
          xml.size() > MaxXmlBytes)
        return false;
      return connection_.send(encodeXml(xml));
    }

    void handleConnect(const gloox::ConnectionBase* connection) override
    {
      if (connection != &connection_)
        return;
      frames_ = XmlFrames{};
      closing_ = false;
      application_.handleConnect(connection);
    }

    void handleReceivedData(const gloox::ConnectionBase* connection,
                            const std::string& bytes) override
    {
      if (connection != &connection_ || closing_)
        return;
      const bool valid = frames_.feed(bytes,
                                      [&](std::string xml)
                                      {
                                        if (!closing_)
                                          application_.handleReceivedData(&connection_, xml);
                                      });
      if (!valid && !closing_)
        close(gloox::ConnIoError);
    }

    void handleDisconnect(const gloox::ConnectionBase* connection,
                          gloox::ConnectionError reason) override
    {
      if (connection != &connection_ || closing_)
        return;
      closing_ = true;
      application_.handleDisconnect(connection,
                                    frames_.completeAtEof() ? reason : gloox::ConnIoError);
    }

    void close(gloox::ConnectionError reason = gloox::ConnUserDisconnected)
    {
      if (closing_)
        return;
      closing_ = true; // Guard against a synchronous lower disconnect callback.
      connection_.disconnect();
      application_.handleDisconnect(&connection_, reason);
    }

  private:
    gloox::ConnectionBase& connection_;
    gloox::ConnectionDataHandler& application_;
    XmlFrames frames_;
    bool closing_ = false;
  };
} // namespace tutorial
