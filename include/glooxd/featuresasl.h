/*
  Copyright (c) 2009-2013 by Jakob Schroeter <js@camaya.net>
  This file is part of the glooxd library. http://camaya.net/glooxd

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/


#ifndef FEATURESASL_H__
#define FEATURESASL_H__

#include "glooxd.h"
#include "streamfeature.h"

#include <gloox/gloox.h>
#include <gloox/jid.h>

namespace gloox
{
  class DataForm;
}

namespace glooxd
{

  class AuthenticationHandler;

  /**
   * @brief An abstraction of the SASL stream feature.
   *
   * @author Jakob Schroeter <js@camaya.net>
   * @since 0.2
   */
  class GLOOXD_API FeatureSASL : public StreamFeature
  {
    public:
      /**
       * Constructor.
       * @param TLSrequired Set this to true if authentication should only be offered
       * over encrypted streams.
       * @param authHandler An AuthenticationHandler that will perform authentication.
       * @param saslMechs The SASL mechanisms which should be allowed/offered. ORed
       * list of gloox::SaslMechanism. Defaults to gloox::SaslMechAll, i.e all suopported
       * ones (by glooxd; you'll most likely want to narrow this down as it includes
       * SASL ANONYMOUS, for example).
       */
      FeatureSASL( bool TLSrequired, AuthenticationHandler* authHandler, int saslMechs = gloox::SaslMechAll );

      /**
       * virtual destructor.
       */
      virtual ~FeatureSASL() {}

      // reimplemented from StreamFeature
      virtual const std::string& filterString() const;

      // reimplemented from StreamFeature
      virtual gloox::Tag* tag( int state, const std::string& domain );

      // reimplemented from StreamFeature
      virtual StreamFeature* newInstance() const
      {
        return new FeatureSASL( m_TLSreq, m_authHandler, m_saslMechs );
      }

      // reimplemented from StreamFeature
      virtual void handleTag( gloox::Tag* tag );

    private:
      void doSASLDIGESTMD5();
      void decodeSASLDIGESTMD5Step2( const std::string& cdata );
      void decodeSASLDIGESTMD5Step3();
      void decodeSASLPLAIN( const std::string& cdata );
      void doSASLANONYMOUS();

      void saslFailed();

      enum State
      {
        SASLOffered,
        SASLChecking,
        SASLEnabled,
        SASLCanceled
      };

      State m_state;
      AuthenticationHandler* m_authHandler;
      int m_saslMechs;
      bool m_TLSreq;

      bool m_md5Step2;
      std::string m_md5Nonce;

      gloox::SaslMechanism m_selectedMech;

  };

}

#endif // FEATURESASL_H__
