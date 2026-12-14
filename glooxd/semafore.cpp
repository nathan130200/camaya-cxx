/*
  Copyright (c) 2009-2013 by Jakob Schroeter <js@camaya.net>
  This file is part of the glooxd library. http://camaya.net/glooxd

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/

#include "semafore.h"
#include <condition_variable>
#include <mutex>
#include <stdexcept>
#include <limits>

namespace glooxd
{
  namespace util
  {
    class Semaphore::SemaphoreImpl
    {
    public:
      explicit SemaphoreImpl(int initial) : count(initial)
      {
        if (initial < 0)
          throw std::invalid_argument("negative semaphore count");
      }
      std::mutex mutex;
      std::condition_variable ready;
      unsigned long count;
    };
    Semaphore::Semaphore(int value) : m_semaphore(new SemaphoreImpl(value)) {}
    Semaphore::~Semaphore()
    {
      delete m_semaphore;
    }
    void Semaphore::wait()
    {
      std::unique_lock<std::mutex> lock(m_semaphore->mutex);
      m_semaphore->ready.wait(lock, [this] { return m_semaphore->count != 0; });
      --m_semaphore->count;
    }
    bool Semaphore::trywait()
    {
      std::lock_guard<std::mutex> lock(m_semaphore->mutex);
      if (!m_semaphore->count)
        return false;
      --m_semaphore->count;
      return true;
    }
    void Semaphore::post()
    {
      {
        std::lock_guard<std::mutex> lock(m_semaphore->mutex);
        if (m_semaphore->count == std::numeric_limits<unsigned long>::max())
          throw std::overflow_error("semaphore count overflow");
        ++m_semaphore->count;
      }
      m_semaphore->ready.notify_one();
    }
  } // namespace util
} // namespace glooxd
