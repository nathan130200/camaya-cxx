/*
  Copyright (c) 2009-2023 by Jakob Schröter <js@camaya.net>
  This file is part of the gloox library. http://camaya.net/gloox

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/

#include "tlsopensslserver.h"

#if defined(HAVE_OPENSSL) && !defined(__SYMBIAN32__)
namespace gloox
{
  OpenSSLServer::OpenSSLServer(TLSHandler* handler) : OpenSSLBase(handler) {}
  OpenSSLServer::~OpenSSLServer() = default;

  bool OpenSSLServer::setType()
  {
    m_ctx = SSL_CTX_new(TLS_server_method());
    if (!m_ctx)
      return false;
    SSL_CTX_set_options(m_ctx, SSL_OP_NO_SSLv3);
    return true;
  }

  int OpenSSLServer::handshakeFunction()
  {
    return SSL_accept(m_ssl);
  }

  bool OpenSSLServer::privateInit()
  {
    SSL_CTX_set_options(m_ctx, SSL_OP_CIPHER_SERVER_PREFERENCE);
    return SSL_CTX_set_dh_auto(m_ctx, 1) == 1;
  }
} // namespace gloox
#endif
