/*
  Copyright (c) 2008-2013 by Jakob Schroeter <js@camaya.net>
  This file is part of the glooxd library. http://camaya.net/glooxd

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/


#ifndef AUTHENTICATIONHANDLER_H__
#define AUTHENTICATIONHANDLER_H__

#include "macros.h"

#include <string>

namespace gloox
{
  class JID;
}

namespace glooxd
{

  /**
   * @brief
   *
   * @author Jakob Schroeter <js@camaya.net>
   */
  class GLOOXD_API AuthenticationHandler
  {
    public:
      /**
       * Virtual destructor.
       */
      virtual ~AuthenticationHandler() {}

      /**
       * This function is called if the server needs to determine if a given user account
       * exists. The function only gets called if there is no
       * open session associated with the JID.
       * @param bare The user account in 'bare JID' (user@domain) form.
       * @return @b True if the account exists, @b false otherwise.
       */
      virtual bool handleUserRequest( const gloox::JID& bare ) = 0;

      /**
       * This function will be called for SASL PLAIN authentication
       * requests.
       * @param authzid The authzid (authorization ID).
       * @param authcid The authcid (authentication ID, username).
       * @param password The password.
       * @return @b True if the username/password combo is OK, @b false otherwise.
       */
      virtual bool handleSASLPlain( const std::string& authzid,
                                    const std::string& authcid,
                                    const std::string& password ) = 0;

      /**
       * This function will be called for SASL DIGEST-MD5 authentication
       * requests. You have to fill in the password parameter, so that the caller (glooxd)
       * can use it. It is required for calculating the challenge for the client.
       * @param username The username the client wants to log in as.
       * @param realm The realm (domain) the client wants to log in to.
       * @param authzid The authzid (authentication ID). The username the client wants to authenticate as.
       * @param password The password. This needs to be filled in.
       */
     virtual void handleSASLDigestMD5(  const std::string& username,
                                        const std::string& realm,
                                        const std::string& authzid,
                                        std::string& password ) = 0;
  };

}

#endif // AUTHENTICATIONHANDLER_H__
