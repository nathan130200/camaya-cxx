#ifndef SIMPLESERVER_Included
#define SIMPLESERVER_Included

#include <glooxd/authenticationhandler.h>
#include <glooxd/c2s.h>
#include <glooxd/certificateprovider.h>
#include <glooxd/rosterprovider.h>
#include <glooxd/privatexmlprovider.h>

#include <gloox/loghandler.h>
#include <gloox/jid.h>
#include <gloox/logsink.h>
#include <gloox/tag.h>

#include <string>

/**
 * @brief Implements a simple server using glooxd's components.
 *
 * @author Jakob Schroeter <js@camaya.net>
 */
class SimpleServer : gloox::LogHandler, glooxd::AuthenticationHandler, glooxd::RosterProvider, glooxd::CertificateProvider, glooxd::PrivateXMLProvider
{
public:
    /**
     * Constructor.
     */
    SimpleServer();

    /**
     * Destructor.
     */
    ~SimpleServer();

    // reimplemented from AuthenticationHandler
    virtual bool handleUserRequest(const gloox::JID &bare);

    // reimplemented from AuthenticationHandler
    virtual bool handleSASLPlain(const std::string &authzid,
                                 const std::string &authcid,
                                 const std::string &password);

    // reimplemented from AuthenticationHandler
    virtual void handleSASLDigestMD5(const std::string &username,
                                     const std::string &realm,
                                     const std::string &authzid,
                                     std::string &password);

    // reimplemented from gloox::LogHandler
    virtual void handleLog(gloox::LogLevel level, gloox::LogArea area, const std::string &message);

    // reimplemented from RosterProvider
    virtual const glooxd::Roster getRoster(const gloox::JID &jid);

    // reimplemented from CertificateProvider
    virtual const std::string handleCertificateRequest(const std::string &domain);

    virtual const std::string handleKeyRequest(const std::string &domain);

    // reimplemented from PrivateXMLProvider
    virtual gloox::Tag *getPrivateXML(const gloox::JID &jid, const gloox::Tag *root);

private:
    gloox::LogSink m_log;
};

#endif //! SIMPLESERVER_Included