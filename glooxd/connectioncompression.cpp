/*
 * Copyright (c) 2009-2013 by Jakob Schroeter <js@camaya.net>
 * This file is part of the gloox library. http://camaya.net/gloox
 *
 * This software is distributed under a license. The full license
 * agreement can be found in the file LICENSE in this distribution.
 * This software may not be copied, modified, sold or distributed
 * other than expressed in the named license agreement.
 *
 * This software is distributed without any warranty.
 */

#include "connectioncompression.h"

#include <gloox/compressiondefault.h>
#include <gloox/compressionbase.h>
#include <gloox/gloox.h>
#include <gloox/logsink.h>

namespace glooxd
{

  ConnectionCompression::ConnectionCompression(gloox::ConnectionDataHandler* cdh,
                                               gloox::ConnectionBase* conn,
                                               const gloox::LogSink& log)
      : gloox::ConnectionBase(cdh), m_connection(conn), m_compression(0), m_log(log)
  {
    if (m_connection)
      m_connection->registerConnectionDataHandler(this);
  }

  ConnectionCompression::ConnectionCompression(gloox::ConnectionBase* conn,
                                               const gloox::LogSink& log)
      : gloox::ConnectionBase(0), m_connection(conn), m_compression(0), m_log(log)
  {
    if (m_connection)
      m_connection->registerConnectionDataHandler(this);
  }

  ConnectionCompression::~ConnectionCompression()
  {
    delete m_connection;
    delete m_compression;
  }

  void ConnectionCompression::setConnectionImpl(gloox::ConnectionBase* connection)
  {
    if (connection == m_connection)
      return;
    if (m_connection)
    {
      m_connection->registerConnectionDataHandler(0);
      delete m_connection;
    }
    m_connection = connection;

    if (m_connection)
      m_connection->registerConnectionDataHandler(this);
  }

  gloox::ConnectionError ConnectionCompression::connect()
  {
    if (!m_connection)
      return gloox::ConnNotConnected;

    if (m_state == gloox::StateConnected)
      return gloox::ConnNoError;

    if (!m_compression)
      m_compression = new gloox::CompressionDefault(this);

    if (!m_compression)
      return gloox::ConnCompressionFailed;

    if (!m_compression->init())
      return gloox::ConnCompressionFailed;

    m_state = gloox::StateConnected;

    if (m_connection->state() != gloox::StateConnected)
      return m_connection->connect();

    return gloox::ConnNoError;
  }

  gloox::ConnectionError ConnectionCompression::recv(int timeout)
  {
    if (m_connection && m_connection->state() == gloox::StateConnected)
      return m_connection->recv(timeout);

    return gloox::ConnNotConnected;
  }

  bool ConnectionCompression::send(const std::string& data)
  {
    if (!m_compression)
      return false;

    m_compression->compress(data);
    return true;
  }

  gloox::ConnectionError ConnectionCompression::receive()
  {
    if (m_connection)
      return m_connection->receive();
    else
      return gloox::ConnNotConnected;
  }

  void ConnectionCompression::disconnect()
  {
    if (m_connection)
      m_connection->disconnect();

    cleanup();
  }

  void ConnectionCompression::cleanup()
  {
    if (m_connection)
      m_connection->cleanup();
    if (m_compression)
      m_compression->cleanup();
    delete m_compression;
    m_compression = 0;
    m_state = gloox::StateDisconnected;
  }

  void ConnectionCompression::getStatistics(long int& totalIn, long int& totalOut)
  {
    if (m_connection)
      m_connection->getStatistics(totalIn, totalOut);
  }

  gloox::ConnectionBase* ConnectionCompression::newInstance() const
  {
    gloox::ConnectionBase* newConn = 0;
    if (m_connection)
      newConn = m_connection->newInstance();
    return new ConnectionCompression(m_handler, newConn, m_log);
  }

  void ConnectionCompression::handleReceivedData(const gloox::ConnectionBase* /*connection*/,
                                                 const std::string& data)
  {
    if (m_compression)
      m_compression->decompress(data);
  }

  void ConnectionCompression::handleConnect(const gloox::ConnectionBase* /*connection*/)
  {
    if (m_handler)
      m_handler->handleConnect(this);
  }

  void ConnectionCompression::handleDisconnect(const gloox::ConnectionBase* /*connection*/,
                                               gloox::ConnectionError reason)
  {
    cleanup();
    if (m_handler)
      m_handler->handleDisconnect(this, reason);
  }

  void ConnectionCompression::handleCompressedData(const std::string& data)
  {
    if (m_connection)
      m_connection->send(data);
  }

  void ConnectionCompression::handleDecompressedData(const std::string& data)
  {
    if (m_handler)
      m_handler->handleReceivedData(this, data);
  }

} // namespace glooxd
