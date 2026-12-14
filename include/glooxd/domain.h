/*
  Copyright (c) 2009-2013 by Jakob Schroeter <js@camaya.net>
  This file is part of the glooxd library. http://camaya.net/glooxd

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/


#ifndef DOMAIN_H__
#define DOMAIN_H__

#include "macros.h"

#include <string>

namespace glooxd
{

  class AuthenticationHandler;

  /**
   * @brief An abstraction of a XMPP domain and its configuration.
   *
   * @author Jakob Schroeter <js@camaya.net>
   * @since 0.2
   */
  class GLOOXD_API Domain
  {
    public:
      /**
       * Constructor.
       */
      Domain( const std::string& name, const std::string& /*interface*/,
              unsigned short /*port*/ )
        : m_name( name ), m_authHandler( 0 )
      {}

      /**
       * Destructor.
       */
      ~Domain() {}

      /**
       *
       */
      bool addInterface( const std::string& /*interface*/, unsigned int /*port*/ ) { return false; }
      /**
       * Sets the AuthenticationHandler to use for this domain. If none is set,
       * the default AuthenticationHandler (the DomainManager's) will be used.
       * @param ah The AuthenticationHandler to use for this domain.
       */
      void setAuthHandler( AuthenticationHandler* ah ) { m_authHandler = ah; }

      /**
       * Returns the domain's AuthenticationHandler, if any.
       * @return The domain's AuthenticationHandler, if any.
       */
      AuthenticationHandler* authHandler() const { return m_authHandler; }

      /**
       * Sets the domain's private key, certificate, and the signing
       * Certificate Authority's certificate (chain).
       * @param key The path to the private key.
       * @param cert The path to the certificate (chain).
       */
      void setCertificates( const std::string& _key,
                            const std::string& _cert )
      {
        m_key = _key;
        m_cert = _cert;
      }

      /**
       * Returns the path of the private key file.
       * @return The server's private key file.
       */
      const std::string& key() const { return m_key; }

      /**
       * Returns the path of the public certificate file.
       * @return The server's certificate file.
       */
      const std::string& cert() const { return m_cert; }

    private:
      std::string m_name;
      std::string m_cert;
      std::string m_key;

      AuthenticationHandler* m_authHandler;

  };

}

#endif // DOMAIN_H__
