/*
  Copyright (c) 2009-2013 by Jakob Schroeter <js@camaya.net>
  This file is part of the glooxd library. http://camaya.net/glooxd

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/

#include "confighandler.h"
#include "configmanager.h"
#include "servereventhandler.h"
#include <gloox/logsink.h>
#include <gloox/mutexguard.h>
#include <gloox/util.h>
#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

namespace glooxd
{
  namespace
  {
    template <typename List, typename Method, typename... Args>
    void notifyHandlers(List& handlers, Method method, const Args&... args)
    {
      const auto snapshot = handlers;
      for (auto* handler : snapshot)
      {
        if (std::find(handlers.begin(), handlers.end(), handler) != handlers.end())
          (handler->*method)(args...);
      }
    }
  } // namespace

  bool ConfigManager::Interface::hasDomain(const std::string& domain)
  {
    return std::find(m_domains.begin(), m_domains.end(), domain) != m_domains.end();
  }

  ConfigManager::ConfigManager(const gloox::LogSink& log) : m_logInstance(log) {}

  ConfigManager::~ConfigManager()
  {
    gloox::util::clearList(m_c2sInterfaces);
  }

  void ConfigManager::registerConfigHandler(ConfigHandler* handler)
  {
    if (!handler)
      return;
    gloox::util::MutexGuard lock(m_configHandlersMutex);
    if (std::find(m_configHandlers.begin(), m_configHandlers.end(), handler) ==
        m_configHandlers.end())
      m_configHandlers.push_back(handler);
  }

  void ConfigManager::registerServerEventHandler(ServerEventHandler* handler)
  {
    if (!handler)
      return;
    gloox::util::MutexGuard lock(m_eventHandlersMutex);
    if (std::find(m_eventHandlers.begin(), m_eventHandlers.end(), handler) == m_eventHandlers.end())
      m_eventHandlers.push_back(handler);
  }

  void ConfigManager::removeConfigHandler(ConfigHandler* handler)
  {
    gloox::util::MutexGuard lock(m_configHandlersMutex);
    m_configHandlers.remove(handler);
  }

  void ConfigManager::removeServerEventHandler(ServerEventHandler* handler)
  {
    gloox::util::MutexGuard lock(m_eventHandlersMutex);
    m_eventHandlers.remove(handler);
  }

  void ConfigManager::bindDomain(const std::string& domain, const std::string& interface,
                                 unsigned short port)
  {
    if (domain.empty())
      return;
    {
      gloox::util::MutexGuard lock(m_c2sInterfacesMutex);
      for (auto* entry : m_c2sInterfaces)
      {
        if (entry->interface() == interface && entry->port() == port)
        {
          if (!entry->hasDomain(domain))
            entry->addDomain(domain);
          break;
        }
      }
    }
    gloox::util::MutexGuard lock(m_configHandlersMutex);
    notifyHandlers(m_configHandlers, &ConfigHandler::handleDomainAdded, domain);
  }

  void ConfigManager::unbindDomain(const std::string& domain, const std::string& interface,
                                   unsigned short port)
  {
    if (domain.empty())
      return;
    {
      gloox::util::MutexGuard lock(m_c2sInterfacesMutex);
      for (auto* entry : m_c2sInterfaces)
      {
        if (entry->interface() == interface && entry->port() == port)
        {
          entry->removeDomain(domain);
          break;
        }
      }
    }
    gloox::util::MutexGuard lock(m_configHandlersMutex);
    notifyHandlers(m_configHandlers, &ConfigHandler::handleDomainRemoved, domain);
  }

  bool ConfigManager::addC2SInterface(const std::string& interface, unsigned short port)
  {
    {
      gloox::util::MutexGuard lock(m_c2sInterfacesMutex);
      for (const auto* entry : m_c2sInterfaces)
        if (entry->interface() == interface && entry->port() == port)
          return false;
      auto entry = std::make_unique<Interface>(interface, port);
      m_c2sInterfaces.push_back(entry.get());
      entry.release();
    }
    gloox::util::MutexGuard lock(m_configHandlersMutex);
    notifyHandlers(m_configHandlers, &ConfigHandler::handleC2SInterfaceAdded, interface, port);
    return true;
  }

  bool ConfigManager::removeC2SInterface(const std::string& interface, unsigned short port)
  {
    bool removed = false;
    {
      gloox::util::MutexGuard lock(m_c2sInterfacesMutex);
      for (auto it = m_c2sInterfaces.begin(); it != m_c2sInterfaces.end(); ++it)
      {
        if ((*it)->interface() == interface && (*it)->port() == port)
        {
          delete *it;
          m_c2sInterfaces.erase(it);
          removed = true;
          break;
        }
      }
    }
    if (!removed)
      return false;
    gloox::util::MutexGuard lock(m_configHandlersMutex);
    notifyHandlers(m_configHandlers, &ConfigHandler::handleC2SInterfaceRemoved, interface, port);
    return true;
  }

  bool ConfigManager::findInterface(const std::string& interface, unsigned short port)
  {
    gloox::util::MutexGuard lock(m_c2sInterfacesMutex);
    for (const auto* entry : m_c2sInterfaces)
      if (entry->interface() == interface && entry->port() == port)
        return true;
    return false;
  }

  void ConfigManager::rebind()
  {
    std::vector<std::pair<std::string, int>> interfaces;
    {
      gloox::util::MutexGuard lock(m_c2sInterfacesMutex);
      for (const auto* entry : m_c2sInterfaces)
        interfaces.emplace_back(entry->interface(), entry->port());
    }
    gloox::util::MutexGuard lock(m_configHandlersMutex);
    for (const auto& entry : interfaces)
    {
      notifyHandlers(m_configHandlers, &ConfigHandler::handleC2SInterfaceRemoved, entry.first,
                     entry.second);
      notifyHandlers(m_configHandlers, &ConfigHandler::handleC2SInterfaceAdded, entry.first,
                     entry.second);
    }
  }

  void ConfigManager::shutdown()
  {
    gloox::util::MutexGuard lock(m_configHandlersMutex);
    notifyHandlers(m_configHandlers, &ConfigHandler::handleShutdown);
  }

  bool ConfigManager::checkDomain(const std::string& domain, const std::string& ip, int port)
  {
    gloox::util::MutexGuard lock(m_c2sInterfacesMutex);
    for (auto* entry : m_c2sInterfaces)
      if ((entry->interface().empty() || entry->interface() == ip) && entry->port() == port &&
          entry->hasDomain(domain))
        return true;
    return false;
  }

  void ConfigManager::handleC2SListening(bool listening)
  {
    gloox::util::MutexGuard lock(m_eventHandlersMutex);
    notifyHandlers(m_eventHandlers, &ServerEventHandler::handleC2SListening, listening);
  }

  void ConfigManager::handleS2SListening(bool listening)
  {
    gloox::util::MutexGuard lock(m_eventHandlersMutex);
    notifyHandlers(m_eventHandlers, &ServerEventHandler::handleS2SListening, listening);
  }

  void ConfigManager::handleClientConnected(const gloox::JID jid, const std::string localIP,
                                            int localPort, const std::string remoteIP,
                                            int remotePort)
  {
    gloox::util::MutexGuard lock(m_eventHandlersMutex);
    notifyHandlers(m_eventHandlers, &ServerEventHandler::handleClientConnected, jid, localIP,
                   localPort, remoteIP, remotePort);
  }

  void ConfigManager::handleClientDisconnected(const gloox::JID jid, gloox::ConnectionError error,
                                               gloox::StreamError streamError)
  {
    gloox::util::MutexGuard lock(m_eventHandlersMutex);
    notifyHandlers(m_eventHandlers, &ServerEventHandler::handleClientDisconnected, jid, error,
                   streamError);
  }
} // namespace glooxd
