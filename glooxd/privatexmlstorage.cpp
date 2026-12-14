/*
  Copyright (c) 2009-2013 by Jakob Schroeter <js@camaya.net>
  This file is part of the glooxd library. http://camaya.net/glooxd

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/


#include "privatexmlprovider.h"
#include "privatexmlstorage.h"
#include "taghandler.h"

#include <gloox/tag.h>

#include <cstdio>

namespace glooxd
{

  PrivateXMLStorage::PrivateXMLStorage( SM& sm, TagHandler& router, PrivateXMLProvider* pxp )
    : Plugin( sm, router ), m_handler( pxp )
  {
  }

  PrivateXMLStorage::~PrivateXMLStorage()
  {
  }

  const std::string& PrivateXMLStorage::filterString() const
  {
    static const std::string filter = "/iq[/iq/query[@xmlns='" + gloox::XMLNS_PRIVATE_XML + "']]";
    return filter;
  }

  gloox::Tag* PrivateXMLStorage::getPrivateXML( const gloox::JID& jid, const gloox::Tag* root )
  {
    if( !m_handler )
      return 0;

    return m_handler->getPrivateXML( jid, root );
  }

  bool PrivateXMLStorage::handleTag( const gloox::Tag* tag )
  {
    if( !tag )
      return false;

    printf( "received a private xml request tag!!!!!!!!!! %s\n", tag->xml().c_str() );

    gloox::Tag* q = tag->findChild( "query", gloox::XMLNS, gloox::XMLNS_PRIVATE_XML );

    if( q && tag->hasAttribute( gloox::TYPE, "get" ) )
    {
      const gloox::TagList& c = q->children();
      if( !c.size() )
        return false;

      const gloox::Tag* p = c.front();

      gloox::Tag* re = new gloox::Tag( "iq" );
      re->addAttribute( "id", tag->findAttribute( "id" ) );
      re->addAttribute( "to", tag->findAttribute( "from" ) );
      re->addAttribute( gloox::TYPE, "result" );
      gloox::Tag* q = new gloox::Tag( re, "query" );
      q->setXmlns( gloox::XMLNS_PRIVATE_XML );
      gloox::Tag* xml = getPrivateXML( tag->findAttribute( "from" ), p );
      q->addChild( xml );

      m_router.handleIncomingTag( re );
      return true;
    }
    else if( q && tag->hasAttribute( gloox::TYPE, "set" ) )
    {
    }

    return false;
  }

}
