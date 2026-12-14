/*
  Copyright (c) 2007-2023 by Jakob Schröter <js@camaya.net>
  This file is part of the gloox library. http://camaya.net/gloox

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/

#include "mutex.h"
#include <mutex>

namespace gloox
{
  namespace util
  {
    class Mutex::MutexImpl
    {
    public:
      std::recursive_mutex mutex;
    };
    Mutex::Mutex() : m_mutex(new MutexImpl) {}
    Mutex::~Mutex()
    {
      delete m_mutex;
    }
    void Mutex::lock()
    {
      m_mutex->mutex.lock();
    }
    bool Mutex::trylock()
    {
      return m_mutex->mutex.try_lock();
    }
    void Mutex::unlock()
    {
      m_mutex->mutex.unlock();
    }
  } // namespace util
} // namespace gloox
