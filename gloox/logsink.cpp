/*
  Copyright (c) 2005-2023 by Jakob Schröter <js@camaya.net>
  This file is part of the gloox library. http://camaya.net/gloox

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/

#include "logsink.h"

namespace gloox
{

  LogSink::LogSink() {}

  LogSink::~LogSink() {}

  void LogSink::log(LogLevel level, LogArea area, const std::string& message) const
  {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    const auto handlers = m_logHandlers;
    for (const auto& entry : handlers)
    {
      const auto& info = *entry.second;
      if (info.active && info.level <= level && (info.areas & area))
        entry.first->handleLog(level, area, message);
    }
  }

  void LogSink::registerLogHandler(LogLevel level, int areas, LogHandler* lh)
  {
    if (!lh)
      return;
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    auto previous = m_logHandlers.find(lh);
    if (previous != m_logHandlers.end())
      previous->second->active = false;
    m_logHandlers[lh] = std::make_shared<LogInfo>(LogInfo{level, areas, true});
  }

  void LogSink::removeLogHandler(LogHandler* lh)
  {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    const auto handler = m_logHandlers.find(lh);
    if (handler != m_logHandlers.end())
    {
      handler->second->active = false;
      m_logHandlers.erase(handler);
    }
  }

} // namespace gloox
