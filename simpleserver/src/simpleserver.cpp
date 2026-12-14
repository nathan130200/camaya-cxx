#include "simpleserver.h"

#include <glooxd/c2s.h>
#include <glooxd/certificategenerator.h>
#include <glooxd/discomanager.h>
#include <glooxd/configmanager.h>
#include <glooxd/featurestarttls.h>
#include <glooxd/featuresasl.h>
#include <glooxd/featurecompression.h>
#include <glooxd/featureresourcebind.h>
#include <glooxd/featuresession.h>
#include <glooxd/messagemanager.h>
#include <glooxd/presencemanager.h>
#include <glooxd/rostermanager.h>
#include <glooxd/privatexmlstorage.h>
#include <glooxd/router.h>
#include <glooxd/sm.h>
#include <glooxd/vcardmanager.h>
#include <gloox/gloox.h>
#include <cstdio>
#include <csignal>

using namespace glooxd;

namespace
{
  volatile std::sig_atomic_t stopRequested = 0;

  void requestStop(int)
  {
    stopRequested = 1;
  }

  class SignalGuard
  {
  public:
    SignalGuard()
        : interrupt(std::signal(SIGINT, requestStop)), terminate(std::signal(SIGTERM, requestStop))
    {
      stopRequested = 0;
    }
    ~SignalGuard()
    {
      if (interrupt != SIG_ERR)
        std::signal(SIGINT, interrupt);
      if (terminate != SIG_ERR)
        std::signal(SIGTERM, terminate);
    }

  private:
    using Handler = void (*)(int);
    Handler interrupt;
    Handler terminate;
  };
} // namespace

/*
 * Simple test server using glooxd.
 * If using STARTTLS (enabled below), make sure you have a private rsa key
 * in /tmp/server.key. A certificate will be created automatically and stored
 * in /tmp as well. Adjust paths, domains and ports below as required.
 */

SimpleServer::SimpleServer()
{
  m_log.registerLogHandler(gloox::LogLevelDebug, gloox::LogAreaAll /*
                                | static_cast<gloox::LogArea>( LogAreaC2S )
                                | static_cast<gloox::LogArea>( LogAreaStreamBase )
                                | static_cast<gloox::LogArea>( LogAreaSM )
                                | static_cast<gloox::LogArea>( LogAreaRouter )*/
                           ,
                           this);

  ConfigManager cm(m_log);
  // Do not add domains just yet. They are pushed to components
  // only once, so add them when all components are in place.

  Router r(cm, m_log);

  SM sm(r, cm, m_log, this);
  sm.addPlugin(new RosterManager(sm, r, this));
  sm.addPlugin(new PresenceManager(sm, r, this));
  sm.addPlugin(new MessageManager(sm, r));
  // sm.addPlugin(new VCardManager(sm, r));
  sm.addPlugin(new DiscoManager(sm, r));
  //   sm.addPlugin( new OfflineMessage( sm, r, this ) );
  // sm.addPlugin( new PrivateXMLStorage( sm, r, this ) );
  //   sm.addPlugin( new Privacy( sm, r, this ) );
  // etc

  C2S c2s(r, cm, m_log, sm);
  //   c2s.setStrictXMPP( false ); // relax the rules a bit
  c2s.registerStreamFeature(new FeatureSTARTTLS(true, this));
  c2s.registerStreamFeature(new FeatureSASL(true, this, gloox::SaslMechPlain));
  c2s.registerStreamFeature(new FeatureCompression());
  c2s.registerStreamFeature(new FeatureResourceBind(sm));
  c2s.registerStreamFeature(new FeatureSession());

  cm.addC2SInterface("127.0.0.1", 5222);
  cm.bindDomain("warface", "127.0.0.1", 5222);

  SignalGuard signals;
  while (!stopRequested)
  {
    r.run();
    sm.run();
    c2s.run();
  }
  cm.shutdown();
}

SimpleServer::~SimpleServer() {}

bool SimpleServer::handleUserRequest(const gloox::JID& bare)
{
  printf("user account checked: %s\n", bare.full().c_str());
  return true;
}

bool SimpleServer::handleSASLPlain(const std::string& authzid, const std::string& authcid,
                                   const std::string& password)
{
  printf("SASL PLAIN requested:\n    authzid: %s,\n    authcid: %s,\n    password: %s\n",
         authzid.c_str(), authcid.c_str(), password.c_str());
  // Check credentials here. Return true if ok, false otherwise.
  return true;
}

void SimpleServer::handleSASLDigestMD5(const std::string& username, const std::string& realm,
                                       const std::string& authzid, std::string& password)
{
  printf("SASL DIGEST-MD5 requested:\n    username: %s,\n    realm: %s,\n    authzid: %s\n    "
         "password: test\n",
         username.c_str(), realm.c_str(), authzid.c_str());
  password = "test";
}

const Roster SimpleServer::getRoster(const gloox::JID& jid)
{
  glooxd::Roster rm;

  if (jid.bare() == "js@glooxd.im")
    rm.insert(std::make_pair("admin@glooxd.im", gloox::S10nBoth));
  if (jid.bare() == "admin@glooxd.im")
    rm.insert(std::make_pair("js@glooxd.im", gloox::S10nBoth));

  return rm;
}

const std::string SimpleServer::handleKeyRequest(const std::string& domain)
{
  printf("private key requested for %s\n", domain.c_str());

  return "server.key";
}

const std::string SimpleServer::handleCertificateRequest(const std::string& domain)
{
  printf("cert requested for %s\n", domain.c_str());
  return "server.crt";
}

gloox::Tag* SimpleServer::getPrivateXML(const gloox::JID& jid, const gloox::Tag* root)
{
  if (root && root->name() == "roster" && root->xmlns() == gloox::XMLNS_ROSTER_DELIMITER)
  {
    gloox::Tag* r = new gloox::Tag("roster", "::");
    r->setXmlns(gloox::XMLNS_ROSTER_DELIMITER);
    return r;
  }

  return 0;
}

void SimpleServer::handleLog(gloox::LogLevel level, gloox::LogArea area, const std::string& message)
{
  printf("log: level: %d, area: %d, %s\n", level, area, message.c_str());
}