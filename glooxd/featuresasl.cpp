/*
  Copyright (c) 2009-2013 by Jakob Schroeter <js@camaya.net>
  This file is part of the glooxd library. http://camaya.net/glooxd

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/

#include "authenticationhandler.h"
#include "featuresasl.h"
#include "streambase.h"

#include <gloox/adhoc.h>
#include <gloox/base64.h>
#include <gloox/dataform.h>
#include <gloox/gloox.h>
#include <gloox/iq.h>
#include <gloox/md5.h>
#include <gloox/sha.h>
#include <gloox/util.h>

#include <cstdio>

#include <ctime>

namespace glooxd
{

  FeatureSASL::FeatureSASL( bool TLSrequired, AuthenticationHandler* authHandler, int saslMechs )
    : m_state( SASLCanceled ), m_authHandler( authHandler ), m_saslMechs( saslMechs ),
      m_TLSreq( TLSrequired ), m_md5Step2( false ), m_selectedMech( gloox::SaslMechNone )
  {
  }

  const std::string& FeatureSASL::filterString() const
  {
    static const std::string filter = "/auth[@xmlns='" + gloox::XMLNS_STREAM_SASL + "']"
                                      "|/response[@xmlns='" + gloox::XMLNS_STREAM_SASL + "']";
    return filter;
  }

  gloox::Tag* FeatureSASL::tag( int state, const std::string& /*domain*/ )
  {
    gloox::Tag* t = 0;

    if( ( !m_TLSreq || ( ( state & StateTLS ) == StateTLS ) )
        && ( ( state & StateAuthentication ) != StateAuthentication ) )
    {
      t = new gloox::Tag( "mechanisms" );
      t->setXmlns( gloox::XMLNS_STREAM_SASL );
      if( ( m_saslMechs & gloox::SaslMechAnonymous ) == gloox::SaslMechAnonymous )
        new gloox::Tag( t, "mechanism", "DIGEST-MD5" );
      if( ( m_saslMechs & gloox::SaslMechPlain ) == gloox::SaslMechPlain )
        new gloox::Tag( t, "mechanism", "PLAIN" );
      if( ( m_saslMechs & gloox::SaslMechAnonymous ) == gloox::SaslMechAnonymous )
        new gloox::Tag( t, "mechanism", "ANONYMOUS" );

      m_state = SASLOffered;
    }

    return t;
  }

  void FeatureSASL::handleTag( gloox::Tag* _tag )
  {
    if( !_tag || _tag->xmlns() != gloox::XMLNS_STREAM_SASL )
      return;

    if( _tag->name() == "auth" && m_state == SASLOffered)
    {
      const std::string mech = _tag->findAttribute( "mechanism" );
      if( mech == "PLAIN" && ( m_saslMechs & gloox::SaslMechPlain ) == gloox::SaslMechPlain )
        decodeSASLPLAIN( _tag->cdata() );
      else if( mech == "DIGEST-MD5" && ( m_saslMechs & gloox::SaslMechDigestMd5 ) == gloox::SaslMechDigestMd5 )
        doSASLDIGESTMD5();
      else if( mech == "ANONYMOUS" && ( m_saslMechs & gloox::SaslMechAnonymous ) == gloox::SaslMechAnonymous )
        doSASLANONYMOUS();
    }
    else if( _tag->name() == "response"  && m_state == SASLChecking )
    {
      if( m_selectedMech == gloox::SaslMechDigestMd5 && !m_md5Step2 )
        decodeSASLDIGESTMD5Step2( _tag->cdata() );
      else if( m_selectedMech == gloox::SaslMechDigestMd5 && m_md5Step2 )
        decodeSASLDIGESTMD5Step3();
    }
    else
    {
      saslFailed();
    }
  }

  void FeatureSASL::doSASLDIGESTMD5()
  {
    if( !m_parent )
      return;

    m_selectedMech = gloox::SaslMechDigestMd5;

    srand( static_cast<unsigned int>( time( 0 ) ) );
    gloox::SHA sha;
    sha.feed( gloox::util::long2string( time( 0 ) ) );
    sha.feed( gloox::util::int2string( rand() ) );
    m_md5Nonce = sha.hex();

    m_state = SASLChecking;

    std::string challenge = "realm=\"";
    challenge += m_parent->jid().server();
    challenge += "\",nonce=\"";
    challenge += m_md5Nonce;
    challenge += "\",qop=\"auth\",charset=\"utf-8\",algorithm=\"md5-sess\"";
printf(" chanllenge: %s\n", challenge.c_str() );
    gloox::Tag* s = new gloox::Tag( "challenge", gloox::Base64::encode64( challenge ) );
    s->setXmlns( gloox::XMLNS_STREAM_SASL );
    m_parent->send( s );
  }

  void FeatureSASL::decodeSASLDIGESTMD5Step2( const std::string& cdata )
  {
    if( cdata.empty() || !m_authHandler )
      return;

    m_md5Step2 = true;

    const std::string decoded = gloox::Base64::decode64( cdata );

    std::string username;
    std::string::size_type end = 0;
    std::string::size_type pos = decoded.find( "username=" );
    if( pos != std::string::npos )
    {
      end = decoded.find( '"', pos + 10 );
      username = decoded.substr( pos + 10, end - ( pos + 10 ) );
    }
    else
    {
      saslFailed();
      return;
    }

    std::string realm;
    pos = decoded.find( "realm=" );
    if( pos != std::string::npos )
    {
      end = decoded.find( '"', pos + 7 );
      realm = decoded.substr( pos + 7, end - ( pos + 7 ) );
    }
    else
    {
      saslFailed();
      return;
    }

    pos = decoded.find( "nonce=" );
    if( pos != std::string::npos )
    {
      end = decoded.find( '"', pos + 7 );
      if( decoded.substr( pos + 7, end - ( pos + 7 ) ) != m_md5Nonce )
        saslFailed();
    }
    else
    {
      saslFailed();
      return;
    }

    std::string cnonce;
    pos = decoded.find( "cnonce=" );
    if( pos != std::string::npos )
    {
      end = decoded.find( '"', pos + 8 );
      cnonce = decoded.substr( pos + 8, end - ( pos + 8 ) );
    }
    else
    {
      saslFailed();
      return;
    }

    std::string authzid;
    pos = decoded.find( "authzid=" );
    if( pos != std::string::npos )
    {
      end = decoded.find( '"', pos + 8 );
      authzid = decoded.substr( pos + 8, end - ( pos + 8 ) );
    }

    std::string response;
    pos = decoded.find( "response=" );
    if( pos != std::string::npos )
    {
      response = decoded.substr( pos + 9, 32 );
    }
    else
    {
      saslFailed();
      return;
    }

    std::string password;
    m_authHandler->handleSASLDigestMD5( username, realm, authzid, password );

    gloox::MD5 md5;
    md5.feed( username );
    md5.feed( ":" );
    md5.feed( realm );
    md5.feed( ":" );
    md5.feed( password );
    md5.finalize();
    const std::string& a1_h = md5.binary();
    md5.reset();
    md5.feed( a1_h );
    md5.feed( ":" );
    md5.feed( m_md5Nonce );
    md5.feed( ":" );
    md5.feed( cnonce );
    if( !authzid.empty() )
      md5.feed( ":" + authzid );
    md5.finalize();
    const std::string& a1  = md5.hex();
    md5.reset();
    md5.feed( "AUTHENTICATE:xmpp/" );
    md5.feed( realm );
    md5.finalize();
    const std::string& a2 = md5.hex();
    md5.reset();
    md5.feed( a1 );
    md5.feed( ":" );
    md5.feed( m_md5Nonce );
    md5.feed( ":00000001:" );
    md5.feed( cnonce );
    md5.feed( ":auth:" );
    md5.feed( a2 );
    md5.finalize();

    if( response != md5.hex() )
    {
      gloox::Tag* s = new gloox::Tag( "failure" );
      s->setXmlns( gloox::XMLNS_STREAM_SASL );
      new gloox::Tag( s, "not-authorized" );
      m_parent->send( s );
      saslFailed();
      return;
    }

    m_parent->setUsername( username );

    gloox::Tag* s = new gloox::Tag( "challenge", "cnNwYXV0aD1lYTQwZjYwMzM1YzQyN2I1NTI3Yjg0ZGJhYmNkZmZmZA" );
//     gloox::Base64::encode64( challenge )  );
    s->setXmlns( gloox::XMLNS_STREAM_SASL );
    m_parent->send( s );
  }

  void FeatureSASL::decodeSASLDIGESTMD5Step3()
  {
    m_parent->finishStreamFeature( StateAuthentication );
    m_parent->finishStreamFeature( StateReset );

    gloox::Tag* s = new gloox::Tag( "success" );
    s->setXmlns( gloox::XMLNS_STREAM_SASL );
    m_parent->send( s );
  }

  void FeatureSASL::doSASLANONYMOUS()
  {
    m_state = SASLChecking;
    m_selectedMech = gloox::SaslMechAnonymous;

    m_parent->finishStreamFeature( StateAuthentication );
    m_parent->finishStreamFeature( StateReset );

    srand( static_cast<unsigned int>( time( 0 ) ) );
    gloox::SHA sha;
    sha.feed( gloox::util::long2string( time( 0 ) ) );
    sha.feed( gloox::util::int2string( rand() ) );
    m_parent->setUsername( sha.hex() );

    gloox::Tag* s = new gloox::Tag( "success" );
    s->setXmlns( gloox::XMLNS_STREAM_SASL );
    m_parent->send( s );
  }

  void FeatureSASL::decodeSASLPLAIN( const std::string& cdata )
  {
    if( cdata.empty() )
      return;

    m_selectedMech = gloox::SaslMechPlain;

    const std::string decoded = gloox::Base64::decode64( cdata );

    std::string::size_type pos = decoded.find( '\0', 0 );
    if( pos == std::string::npos )
    {
      m_parent->disconnect( gloox::ConnAuthenticationFailed );
      return;
    }

    const gloox::JID authzid( decoded.substr( 0, pos ) );

    std::string::size_type pos2 = decoded.find( '\0', pos + 1 );
    if( pos2 == std::string::npos )
    {
      m_parent->disconnect( gloox::ConnAuthenticationFailed );
      return;
    }

    const std::string& authcid = decoded.substr( pos + 1, pos2 - 1 );
    const std::string& password = decoded.substr( pos2 + 1 );

    m_state = SASLChecking;
    bool success = false;
    if( m_authHandler )
      success = m_authHandler->handleSASLPlain( authzid.bare(),
                                                authcid, password );

    gloox::Tag* s = new gloox::Tag( success ? "success" : "failure" );
    s->setXmlns( gloox::XMLNS_STREAM_SASL );
    m_parent->send( s );

    if( success )
    {
      m_parent->finishStreamFeature( StateAuthentication );
      m_parent->finishStreamFeature( StateReset );
      if( authzid )
      {
        const gloox::JID a( authzid );
        m_parent->setUsername( a.username() );
        m_parent->setServer( a.server() );
      }
      else
      {
        std::string::size_type pos3 = authcid.find( '@', 0 );
        if( pos3 == std::string::npos )
        {
          m_parent->setUsername( authcid );
        }
        else
        {
          const gloox::JID a( authcid );
          m_parent->setUsername( a.username() );
          m_parent->setServer( a.server() );
        }
      }

      m_state = SASLEnabled;
    }
    else
    {
      saslFailed();
    }
  }

  void FeatureSASL::saslFailed()
  {
    m_state = SASLCanceled;
    m_parent->disconnect( gloox::ConnAuthenticationFailed );
  }

}
