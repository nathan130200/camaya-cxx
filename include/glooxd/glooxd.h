/*
  Copyright (c) 2008-2013 by Jakob Schroeter <js@camaya.net>
  This file is part of the glooxd library. http://camaya.net/glooxd

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/


/*! @mainpage glooxd API Documentation
 *
 * @section contents Contents
 * @ref intro_sec <br>
 * @ref c2s_sec <br>
 * @ref auth_sec <br>
 * @ref roster_sec <br>
 * @ref basicserver_sec <br>
 * @ref knownissues_sec <br>
 * <br>
 *
 * @section intro_sec Introduction
 *
 * The design of <a href='http://camaya.net/glooxd'>glooxd</a> closely follows the design of its
 * underlying library, <a href='http://camaya.net/gloox'>gloox</a>, and tries to re-use as much
 * as possible from it.
 *
 * Amongst others, the design features:
 * @li Stream encryption
 * @li Stream compression
 * @li Pluggable stream features
 * @li Pluggable client connections
 *
 * @section c2s_sec Client-2-Server connections
 *
 * Client-2-Server connections are handled by @link glooxd::C2S C2S @endlink instances.
 * You need at least one @link glooxd::C2S C2S @endlink instance, which can handle as
 * many domains as you like.
 *
 * @section auth_sec Authentication
 *
 * When a client connects, it will be able to use SASL PLAIN only for authentication (for now).
 * Use the @link glooxd::AuthenticationHandler AuthenticationHandler @endlink to check the credentials supplied by the client.
 *
 * @section roster_sec Roster Management
 *
 * There is no Roster Management by means of XMPP implemented yet. However,
 * by using the @link glooxd::RosterProvider RosterProvider @endlink,
 * you can send a custom roster to clients.
 *
 * @section basicserver_sec Basic Server
 *
 * To set up a basic server, use code similar to this:
 * @code
 * ConfigManager cm( m_log );
 * // Do not add domains just yet. They are pushed to components
 * // only once, so add them when all components are in place.
 *
 * Router r( cm, m_log );
 *
 * SM sm( r, cm, m_log, this );
 * sm.addPlugin( new RosterManager( sm, r, this ) );
 * sm.addPlugin( new PresenceManager( sm, r, this ) );
 * sm.addPlugin( new MessageManager( sm, r, this ) );
 * sm.addPlugin( new VCardManager( sm, r ) );
 * sm.addPlugin( new DiscoManager( sm, r ) );
 *
 * C2S c2s( r, cm, m_log, sm );
 * c2s.registerStreamFeature( new FeatureSTARTTLS( true, this ) );
 * c2s.registerStreamFeature( new FeatureSASL( this ) );
 * c2s.registerStreamFeature( new FeatureCompression() );
 * c2s.registerStreamFeature( new FeatureResourceBind( sm ) );
 * c2s.registerStreamFeature( new FeatureSession() );

 * // It's ok to add domains and interfaces now.
 * cm.addC2SInterface( gloox::EmptyString, 6222 );
 * cm.bindDomain( "yourdomain.com", gloox::EmptyString, 6222 );
 * @endcode
 *
 * @section knownissues_sec Known Issues and Shortcomings
 *
 * @li Server-2-server connections are not supported,
 * @li Subscriptions are not handled at all,
 * @li Roster management (add, remove) is not available,
 * @li Presence priority is not taken into account at all,
 * @li Messages to bare JIDs are sent to all connected resources,
 */

#ifndef GLOOXD_H__
#define GLOOXD_H__

#include "macros.h"

#include <gloox/gloox.h>

#include <string>
#include <list>

namespace gloox
{
  class Tag;
}

/**
 * @brief The principal namespace for glooxd, an embeddable XMPP
 * server.
 *
 * @author Jakob Schroeter <js@camaya.net>
 */
namespace glooxd
{

  class StreamFeature;

  /** Supported stream version (major). */
  GLOOXD_API extern const std::string XMLNS_SERVER;

  /** Supported stream version (major). */
  GLOOXD_API extern const std::string XMPP_STREAM_VERSION_MAJOR;

  /** Supported stream version (minor). */
  GLOOXD_API extern const std::string XMPP_STREAM_VERSION_MINOR;

  /** glooxd private namespace */
  GLOOXD_API extern const std::string XMLNS_GLOOXD;

  /** glooxd version */
  GLOOXD_API extern const std::string GLOOXD_VERSION;

  /** glooxd internal domain (address suffix) */
  GLOOXD_API extern const std::string GLOOXD_DOMAIN;

  /**
   * glooxd log areas.
   */
  enum LogArea
  {
    LogAreaC2S                        = 0x1000000, /**< Log messages from C2S. */
    LogAreaSM                         = 0x2000000, /**< Log messages from SM. */
    LogAreaS2S                        = 0x4000000, /**< Log messages from S2S. */
    LogAreaRouter                     = 0x8000000, /**< Log messages from Router. */
    LogAreaStreamBase                 = 0x10000000,/**< Log messages from a StreamBase. */
    LogAreaClientStream               = 0x20000000,/**< Log messages from a ClientStream (i.e. a s2s connection). */
    LogAreaServerStream               = 0x40000000 /**< Log messages from a ServerStream (i.e. a c2s connection). */
  };

  /**
   * Describes the current stream state.
   */
  enum StreamState
  {
    StateDisconnected       =  0,   /**< No client connected. */
    StateReset              =  1,   /**< The stream has been reset, stream greeting expected */
    StateTransportConnected =  2,   /**< We have someone connected on the other end. */
    StateTLS                =  4,   /**< TLS handshake complete, stream encrypted. */
    StateAuthentication     =  8,   /**< Client authenticated. */
    StateCompression        = 16,   /**< Stream compressed. */
    StateDone               = 32,   /**< Stream initiation is done. */
    StateReallyDone         = 64    /**< Stream init really done. */
  };

  /**
   * A list of stream features.
   */
  typedef std::list<StreamFeature*> FeatureList;

  /**
   * Returns a customized error stanza depending on the given
   * parameters.
   * @param tag A Tag to reply to.
   * @param se A StanzaError to include in the reply.
   * @param type A StanzaErrorType to include.
   */
  gloox::Tag* returnError( const gloox::Tag* tag,
                           gloox::StanzaError se = gloox::StanzaErrorServiceUnavailable,
                           gloox::StanzaErrorType type = gloox::StanzaErrorTypeCancel);

}

extern "C"
{
  GLOOXD_API const char* glooxd_version();
}

#endif // GLOOXD_H__
