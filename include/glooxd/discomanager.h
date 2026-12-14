/*
  Copyright (c) 2009-2013 by Jakob Schroeter <js@camaya.net>
  This file is part of the glooxd library. http://camaya.net/glooxd

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/


#ifndef DISCOMANAGER_H__
#define DISCOMANAGER_H__

#include "glooxd.h"
#include "plugin.h"

namespace gloox
{
  class JID;
  class Tag;
}

namespace glooxd
{

  /**
   * @brief An implementation of the server-side disco management.
   *
   * @author Jakob Schroeter <js@camaya.net>
   * @since 0.2
   */
  class GLOOXD_API DiscoManager : public Plugin
  {
    public:
      /**
       * Constructor.
       * @param sm The SM to use.
       * @param router The Router to use.
       */
      DiscoManager( SM& sm, TagHandler& router );

      /**
       * Virtual destructor.
       */
      virtual ~DiscoManager();

      // reimplemented from Plugin
      virtual bool handleTag( const gloox::Tag* tag );

      // reimplemented from Plugin
      virtual const std::string& filterString() const;

    private:

  };

}

#endif // DISCOMANAGER_H__
