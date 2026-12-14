/*
  Copyright (c) 2004-2023 by Jakob Schröter <js@camaya.net>
  This file is part of the gloox library. http://camaya.net/gloox

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/

#include "gloox.h"

#include "config.h"

#include "connectiontcpserver.h"
#include "connectiontcpclient.h"
#include "connectionhandler.h"
#include "dns.h"
#include "logsink.h"
#include "mutex.h"
#include "mutexguard.h"
#include "util.h"
#include <memory>

#ifdef __MINGW32__
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

#if (!defined(_WIN32) && !defined(_WIN32_WCE)) || defined(__SYMBIAN32__)
#include <netinet/in.h>
#include <arpa/nameser.h>
#include <resolv.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/select.h>
#include <unistd.h>
#include <errno.h>
#endif

#if defined(_WIN32) && !defined(__SYMBIAN32__)
#include <winsock2.h>
#include <ws2tcpip.h>
#elif defined(_WIN32_WCE)
#include <winsock2.h>
#endif

#include <cstdlib>
#include <string>

#ifndef _WIN32_WCE
#include <sys/types.h>
#endif

// remove for 1.1
#ifndef INVALID_SOCKET
#define INVALID_SOCKET -1
#endif

namespace gloox
{

  ConnectionTCPServer::ConnectionTCPServer(ConnectionHandler* ch, const LogSink& logInstance,
                                           const std::string& ip, int port)
      : ConnectionTCPBase(0, logInstance, ip, port), m_connectionHandler(ch)
  {
  }

  ConnectionTCPServer::~ConnectionTCPServer() {}

  ConnectionBase* ConnectionTCPServer::newInstance() const
  {
    return new ConnectionTCPServer(m_connectionHandler, m_logInstance, m_server, m_port);
  }

  ConnectionError ConnectionTCPServer::connect()
  {
    util::MutexGuard lock(m_sendMutex);
    if (m_socket >= 0 && m_state == StateConnected)
      return ConnNoError;

    // Initialize the platform socket runtime before resolving a listener address.
    SocketHandle initial = DNS::getSocket(m_logInstance);
    if (initial < 0)
      return ConnIoError;
    DNS::closeSocket(initial, m_logInstance);

    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;
    addrinfo* addresses = nullptr;
    const std::string port = util::int2string(m_port);
    if (getaddrinfo(m_server.empty() ? nullptr : m_server.c_str(), port.c_str(), &hints,
                    &addresses) != 0)
      return ConnDnsError;
    std::unique_ptr<addrinfo, decltype(&freeaddrinfo)> resolved(addresses, &freeaddrinfo);

    for (addrinfo* address = addresses; address; address = address->ai_next)
    {
      const SocketHandle socket = DNS::getSocket(address->ai_family, address->ai_socktype,
                                                 address->ai_protocol, m_logInstance);
      if (socket < 0)
        continue;
      if (::bind(socket, address->ai_addr, static_cast<int>(address->ai_addrlen)) == 0 &&
          ::listen(socket, 10) == 0)
      {
        m_socket = socket;
        m_state = StateConnected;
        m_cancel = false;
        return ConnNoError;
      }
      DNS::closeSocket(socket, m_logInstance);
    }
    m_socket = -1;
    m_state = StateDisconnected;
    return ConnIoError;
  }

  ConnectionError ConnectionTCPServer::recv(int timeout)
  {
    m_recvMutex.lock();

    if (m_cancel || m_socket < 0 || !m_connectionHandler)
    {
      m_recvMutex.unlock();
      return ConnNotConnected;
    }

    if (!dataAvailable(timeout))
    {
      m_recvMutex.unlock();
      return ConnNoError;
    }

    struct sockaddr_storage they;
#ifdef _WIN32
    int addr_size = sizeof(sockaddr_storage);
#else
    socklen_t addr_size = sizeof(sockaddr_storage);
#endif
#if defined(_WIN32) && !defined(__SYMBIAN32__)
    SocketHandle newfd = static_cast<SocketHandle>(accept(
        static_cast<SOCKET>(m_socket), reinterpret_cast<struct sockaddr*>(&they), &addr_size));
#else
    SocketHandle newfd = accept(m_socket, reinterpret_cast<struct sockaddr*>(&they), &addr_size);
#endif

    m_recvMutex.unlock();

    if (newfd < 0)
      return ConnIoError;

    char buffer[INET6_ADDRSTRLEN] = {};
    char portstr[NI_MAXSERV];
    int err =
        getnameinfo(reinterpret_cast<struct sockaddr*>(&they), addr_size, buffer, sizeof(buffer),
                    portstr, sizeof(portstr), NI_NUMERICHOST | NI_NUMERICSERV);
    if (err)
    {
      DNS::closeSocket(newfd, m_logInstance);
      return ConnIoError;
    }

    struct SocketOwner
    {
      SocketHandle socket;
      const LogSink& log;
      ~SocketOwner()
      {
        if (socket >= 0)
          DNS::closeSocket(socket, log);
      }
    } owner{newfd, m_logInstance};
    auto connection = std::make_unique<ConnectionTCPClient>(m_logInstance, buffer, atoi(portstr));
    connection->setSocket(newfd);
    owner.socket = -1;
    m_connectionHandler->handleIncomingConnection(this, connection.release());

    return ConnNoError;
  }

} // namespace gloox
