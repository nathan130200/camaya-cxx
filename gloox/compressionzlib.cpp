/*
  Copyright (c) 2005-2023 by Jakob Schröter <js@camaya.net>
  This file is part of the gloox library. http://camaya.net/gloox

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/

#include "compressionzlib.h"
#ifdef HAVE_ZLIB
#include "mutexguard.h"
#include <array>
#include <limits>

namespace gloox
{
  CompressionZlib::CompressionZlib(CompressionDataHandler* handler)
      : CompressionBase(handler), m_zinflate{}, m_zdeflate{}
  {
  }

  bool CompressionZlib::init()
  {
    util::MutexGuard lock(m_compressMutex);
    cleanup();
    m_zinflate = {};
    m_zdeflate = {};
    if (inflateInit(&m_zinflate) != Z_OK)
      return false;
    if (deflateInit(&m_zdeflate, Z_BEST_COMPRESSION) != Z_OK)
    {
      inflateEnd(&m_zinflate);
      m_zinflate = {};
      return false;
    }
    m_valid = true;
    return true;
  }

  CompressionZlib::~CompressionZlib()
  {
    cleanup();
  }

  void CompressionZlib::compress(const std::string& data)
  {
    std::string result;
    {
      util::MutexGuard lock(m_compressMutex);
      if ((!m_valid && !init()) || !m_handler || data.empty())
        return;
      if (data.size() > std::numeric_limits<uInt>::max())
        return;

      std::array<unsigned char, 16384> output{};
      m_zdeflate.avail_in = static_cast<uInt>(data.size());
      m_zdeflate.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.data()));
      do
      {
        m_zdeflate.avail_out = static_cast<uInt>(output.size());
        m_zdeflate.next_out = output.data();
        if (deflate(&m_zdeflate, Z_SYNC_FLUSH) != Z_OK)
        {
          cleanup();
          return;
        }
        result.append(reinterpret_cast<char*>(output.data()), output.size() - m_zdeflate.avail_out);
      } while (m_zdeflate.avail_in || m_zdeflate.avail_out == 0);
    }
    m_handler->handleCompressedData(result);
  }

  void CompressionZlib::decompress(const std::string& data)
  {
    std::string result;
    {
      util::MutexGuard lock(m_compressMutex);
      if ((!m_valid && !init()) || !m_handler || data.empty())
        return;
      if (data.size() > std::numeric_limits<uInt>::max())
        return;

      std::array<char, 16384> output{};
      m_zinflate.avail_in = static_cast<uInt>(data.size());
      m_zinflate.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.data()));
      do
      {
        m_zinflate.avail_out = static_cast<uInt>(output.size());
        m_zinflate.next_out = reinterpret_cast<Bytef*>(output.data());
        const uInt previousInput = m_zinflate.avail_in;
        const int status = inflate(&m_zinflate, Z_SYNC_FLUSH);
        if (status != Z_OK && status != Z_BUF_ERROR && status != Z_STREAM_END)
        {
          cleanup();
          return;
        }
        result.append(output.data(), output.size() - m_zinflate.avail_out);
        if (status == Z_STREAM_END ||
            (previousInput == m_zinflate.avail_in && m_zinflate.avail_out == output.size()))
          break;
      } while (m_zinflate.avail_in || m_zinflate.avail_out == 0);
    }
    m_handler->handleDecompressedData(result);
  }

  void CompressionZlib::cleanup()
  {
    util::MutexGuard lock(m_compressMutex);
    if (m_valid)
    {
      inflateEnd(&m_zinflate);
      deflateEnd(&m_zdeflate);
      m_valid = false;
    }
  }
} // namespace gloox
#endif
