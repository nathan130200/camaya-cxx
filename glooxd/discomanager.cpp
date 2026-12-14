/*
  Copyright (c) 2009-2013 by Jakob Schroeter <js@camaya.net>
  This file is part of the glooxd library. http://camaya.net/glooxd

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/


#include "sm.h"
#include "taghandler.h"
#include "discomanager.h"
#include "glooxd.h"

#include <gloox/gloox.h>
#include <gloox/iq.h>
#include <gloox/tag.h>
#include <gloox/disco.h>

#include <cstdio>

namespace glooxd
{

  DiscoManager::DiscoManager( SM& sm, TagHandler& router )
    : Plugin( sm, router )
  {
  }

  DiscoManager::~DiscoManager()
  {
  }

  const std::string& DiscoManager::filterString() const
  {
    static const std::string filter = "/iq[/iq/query[@xmlns='" + gloox::XMLNS_DISCO_INFO + "']]"
        "|/iq[/iq/query[@xmlns='" + gloox::XMLNS_DISCO_ITEMS + "']]";
    return filter;
  }

  bool DiscoManager::handleTag( const gloox::Tag* tag )
  {
    if( !tag || tag->name() != "iq" || !tag->hasAttribute( "from" ) )
      return false;

    const std::string& type = tag->findAttribute( "type" );
    if( type == "get" )
    {
    }
    else if( type == "set" )
    {
    }
    else if( type == "result" )
    {
    }
    else if( type == "error" )
    {
    }

    gloox::IQ re( gloox::IQ::Result, tag->findAttribute( "from" ), tag->findAttribute( "id" ) );
    re.setFrom( tag->findAttribute( "to" ) );
    m_router.handleIncomingTag( re.tag() );

    return true;
  }

}
