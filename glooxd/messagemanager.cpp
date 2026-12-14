/*
  Copyright (c) 2009-2013 by Jakob Schroeter <js@camaya.net>
  This file is part of the glooxd library. http://camaya.net/glooxd

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/


#include "messagemanager.h"
#include "taghandler.h"
#include "sm.h"

#include <gloox/tag.h>

#include <cstdio>

namespace glooxd
{

  MessageManager::MessageManager( SM& sm, TagHandler& router )
    : Plugin( sm, router )
  {
  }

  MessageManager::~MessageManager()
  {
  }

  const std::string& MessageManager::filterString() const
  {
    static const std::string filter = "/message";
    return filter;
  }

  bool MessageManager::handleTag( const gloox::Tag* tag )
  {
    if( !tag )
      return false;

#ifdef DEBUG
    printf( "received a message tag!!!!!!!!!! %s\n", tag->xml().c_str() );
#endif

    if( !m_sm.dispatchMessage( tag ) )
    {
      gloox::Tag* m = new gloox::Tag( "message" );
      m->setXmlns( gloox::XMLNS_CLIENT );
      m->addAttribute( "type", "error" );
      m->addAttribute( "to", tag->findAttribute( "from" ) );
      m->addAttribute( "from", tag->findAttribute( "to" ) );
      m->addAttribute( "id", tag->findAttribute( "id" ) );
      gloox::Tag* b = new gloox::Tag( m, "body" );
      gloox::Tag* t = tag->findChild( "body" );
      b->setCData( "The following message could not be delivered."
                   " The recipient is offline and offline storage is"
                   " not enabled (or not implemented...)."
                   + ( ( t ) ? " Your message:\n" + t->cdata() : gloox::EmptyString ) );
      m_router.handleIncomingTag( m );
    }

    return true;
  }


}
