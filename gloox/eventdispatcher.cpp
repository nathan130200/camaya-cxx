/*
  Copyright (c) 2008-2023 by Jakob Schröter <js@camaya.net>
  This file is part of the gloox library. http://camaya.net/gloox

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/

#include "eventdispatcher.h"
#include "eventhandler.h"
#include <vector>

namespace gloox
{

  EventDispatcher::EventDispatcher() {}

  EventDispatcher::~EventDispatcher() {}

  void EventDispatcher::dispatch(const Event& event, const std::string& context, bool remove)
  {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    std::vector<RegistrationPtr> pending;
    const auto range = m_contextHandlers.equal_range(context);
    for (auto it = range.first; it != range.second; ++it)
      pending.push_back(it->second);
    for (const auto& registration : pending)
    {
      if (!registration->active)
        continue;
      if (remove)
      {
        registration->active = false;
        const auto current = m_contextHandlers.equal_range(context);
        for (auto it = current.first; it != current.second; ++it)
          if (it->second == registration)
          {
            m_contextHandlers.erase(it);
            break;
          }
      }
      registration->handler->handleEvent(event);
    }
  }

  void EventDispatcher::dispatch(const Event& event)
  {
    TypeHandlerMap::iterator it = m_typeHandlers.begin();
    for (; it != m_typeHandlers.end(); ++it)
    {
      if ((*it).first == event.eventType())
        (*it).second->handleEvent(event);
    }
  }

  void EventDispatcher::registerEventHandler(EventHandler* eh, const std::string& context)
  {
    if (!eh || context.empty())
      return;

    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    auto registration = std::make_shared<Registration>();
    registration->handler = eh;
    m_contextHandlers.emplace(context, std::move(registration));
  }

  void EventDispatcher::removeEventHandler(EventHandler* eh)
  {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    ContextHandlerMap::iterator it = m_contextHandlers.begin();
    ContextHandlerMap::iterator it2;
    while (it != m_contextHandlers.end())
    {
      it2 = it++;
      if (it2->second->handler == eh)
      {
        it2->second->active = false;
        m_contextHandlers.erase(it2);
      }
    }
  }

} // namespace gloox
