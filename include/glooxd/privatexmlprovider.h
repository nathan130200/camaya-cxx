/*
  Copyright (c) 2008-2013 by Jakob Schroeter <js@camaya.net>
  This file is part of the glooxd library. http://camaya.net/glooxd

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/


#ifndef PRIVATEXMLPROVIDER_H__
#define PRIVATEXMLPROVIDER_H__

#include "macros.h"

#include <gloox/gloox.h>
#include <gloox/jid.h>
#include <gloox/tag.h>

namespace glooxd
{

  /**
   * @brief
   *
   * @author Jakob Schroeter <js@camaya.net>
   */
  class GLOOXD_API PrivateXMLProvider
  {
    public:
      /**
       * Virtual destructor.
       */
      virtual ~PrivateXMLProvider() {}

      /**
       * @param jid The JID to return the privat XML for.
       * @param root The requested root and namespace.
       * @return A Tag full of private XML.
       */
      virtual gloox::Tag* getPrivateXML( const gloox::JID& jid, const gloox::Tag* root ) = 0;

  };

}

#endif // PRIVATEXMLPROVIDER_H__
