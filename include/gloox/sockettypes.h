#ifndef GLOOX_SOCKETTYPES_H__
#define GLOOX_SOCKETTYPES_H__

#include <cstdint>

namespace gloox
{
#ifdef _WIN32
  // SOCKET is pointer-sized on Win64. A signed carrier preserves legacy error codes.
  using SocketHandle = std::intptr_t;
#else
  using SocketHandle = int;
#endif
} // namespace gloox

#endif
