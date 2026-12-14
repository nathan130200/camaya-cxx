/*
  Copyright (c) 2005-2023 by Jakob Schröter <js@camaya.net>
  This file is part of the gloox library. http://camaya.net/gloox

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/

#include "tlsopensslclient.h"

#ifdef HAVE_OPENSSL

namespace gloox
{

  OpenSSLClient::OpenSSLClient(TLSHandler* th, const std::string& server) : OpenSSLBase(th, server)
  {
  }

  OpenSSLClient::~OpenSSLClient() {}

  bool OpenSSLClient::setType()
  {
    m_ctx = SSL_CTX_new(TLS_client_method());
    if (!m_ctx)
      return false;

    SSL_CTX_set_options(m_ctx, SSL_OP_NO_SSLv3);
    return true;
  }

  bool OpenSSLClient::hasChannelBinding() const
  {
    return true;
  }

  const std::string OpenSSLClient::channelBinding() const
  {
    if (!m_ssl || !m_secure)
      return EmptyString;

    if (SSL_version(m_ssl) == TLS1_3_VERSION)
    {
      unsigned char buffer[32] = {};
      const char label[] = "EXPORTER-Channel-Binding";
      if (SSL_export_keying_material(m_ssl, buffer, sizeof(buffer), label, sizeof(label) - 1,
                                     nullptr, 0, 0) != 1)
        return EmptyString;
      return std::string(reinterpret_cast<char*>(buffer), sizeof(buffer));
    }

    unsigned char buffer[128] = {};
    const size_t length = SSL_get_finished(m_ssl, buffer, sizeof(buffer));
    if (length > sizeof(buffer))
      return EmptyString;
    return std::string(reinterpret_cast<char*>(buffer), length);
  }

  const std::string OpenSSLClient::channelBindingType() const
  {
    if (m_ssl && SSL_version(m_ssl) == TLS1_3_VERSION)
    {
      return "tls-exporter";
    }
    else
    {
      return "tls-unique";
    }
  }

  int OpenSSLClient::handshakeFunction()
  {
    return SSL_connect(m_ssl);
  }

} // namespace gloox

#endif // HAVE_OPENSSL
