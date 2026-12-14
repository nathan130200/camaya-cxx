#include <gloox/connectionbase.h>
#include <gloox/connectiondatahandler.h>
#include <gloox/logsink.h>
#include <glooxd/c2s.h>
#include <glooxd/configmanager.h>
#include <glooxd/router.h>
#include <glooxd/sm.h>
#include <glooxd/streambase.h>
#include <glooxd/connectioncompression.h>
#include <glooxd/certificateprovider.h>
#include <glooxd/certificategenerator.h>
#include <glooxd/featurestarttls.h>
#include <gloox/tag.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>
#include <filesystem>
#include <memory>
#include <chrono>

#include <iostream>
#include <stdexcept>

namespace
{
  class Transport : public gloox::ConnectionBase
  {
  public:
    explicit Transport(int& destroyed) : ConnectionBase(nullptr), destroyed(destroyed)
    {
      m_state = gloox::StateConnected;
    }
    ~Transport() override
    {
      ++destroyed;
    }
    gloox::ConnectionError connect() override
    {
      return gloox::ConnNoError;
    }
    gloox::ConnectionError recv(int) override
    {
      if (m_handler)
      {
        m_handler->handleDisconnect(this, gloox::ConnStreamClosed);
        m_handler->handleDisconnect(this, gloox::ConnStreamClosed);
      }
      return gloox::ConnStreamClosed;
    }
    gloox::ConnectionError receive() override
    {
      return recv(0);
    }
    bool send(const std::string&) override
    {
      return true;
    }
    void disconnect() override
    {
      m_state = gloox::StateDisconnected;
    }
    void cleanup() override
    {
      disconnect();
    }
    void getStatistics(long& incoming, long& outgoing) override
    {
      incoming = outgoing = 0;
    }
    gloox::ConnectionBase* newInstance() const override
    {
      return new Transport(destroyed);
    }

  private:
    int& destroyed;
  };

  class Certificates : public glooxd::CertificateProvider
  {
  public:
    Certificates()
    {
      const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
      directory = std::filesystem::temp_directory_path() / ("camaya-test-" + std::to_string(nonce));
      if (!std::filesystem::create_directory(directory))
        throw std::runtime_error("cannot create test certificate directory");
    }
    ~Certificates() override
    {
      std::error_code error;
      std::filesystem::remove_all(directory, error);
    }
    void generate()
    {
      std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)> context(
          EVP_PKEY_CTX_new_id(EVP_PKEY_RSA, nullptr), &EVP_PKEY_CTX_free);
      EVP_PKEY* key = nullptr;
      if (!context || EVP_PKEY_keygen_init(context.get()) <= 0 ||
          EVP_PKEY_CTX_set_rsa_keygen_bits(context.get(), 2048) <= 0 ||
          EVP_PKEY_keygen(context.get(), &key) <= 0)
        throw std::runtime_error("cannot generate test key");
      std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> owned(key, &EVP_PKEY_free);
      std::unique_ptr<BIO, decltype(&BIO_free)> output(BIO_new_file(keyPath().c_str(), "wb"),
                                                       &BIO_free);
      if (!output ||
          PEM_write_bio_PrivateKey(output.get(), key, nullptr, nullptr, 0, nullptr, nullptr) != 1)
        throw std::runtime_error("cannot write test key");
      output.reset();
      if (!glooxd::util::generateCertificate("localhost", keyPath(), certificatePath(), 2048, 1, 1))
        throw std::runtime_error("cannot generate test certificate");
    }
    const std::string handleKeyRequest(const std::string&) override
    {
      return keyPath();
    }
    const std::string handleCertificateRequest(const std::string&) override
    {
      return certificatePath();
    }

  private:
    std::string keyPath() const
    {
      return (directory / "server.key").string();
    }
    std::string certificatePath() const
    {
      return (directory / "server.pem").string();
    }
    std::filesystem::path directory;
  };

  void testPendingHandshake(glooxd::C2S& clients, glooxd::ConfigManager& config,
                            const gloox::LogSink& log)
  {
    Certificates certificates;
    certificates.generate();
    int destroyed = 0;
    {
      glooxd::StreamBase stream(clients, config, new Transport(destroyed), log);
      auto feature = std::make_unique<glooxd::FeatureSTARTTLS>(true, &certificates);
      feature->setParent(&stream);
      std::unique_ptr<gloox::Tag> offered(feature->tag(0, "localhost"));
      if (!offered)
        throw std::runtime_error("TLS feature must be offered with a certificate");
      glooxd::FeatureList features{feature.get()};
      stream.setFeatures(features);
      feature.release();
      gloox::Tag start("starttls");
      start.setXmlns(gloox::XMLNS_STREAM_TLS);
      features.front()->handleTag(&start);
      // No peer handshake bytes arrive. Stream teardown must still own the chain exactly once.
    }
    if (destroyed != 1)
      throw std::runtime_error("pending handshake must release the transport exactly once");
  }
} // namespace

int main()
{
  try
  {
    int destroyed = 0;
    gloox::LogSink log;
    glooxd::ConfigManager config(log);
    glooxd::Router router(config, log);
    glooxd::SM sessions(router, config, log, nullptr);
    {
      glooxd::C2S clients(router, config, log, sessions);
      clients.handleIncomingConnection(nullptr, new Transport(destroyed));
      clients.run();
      testPendingHandshake(clients, config, log);
      if (destroyed != 1)
        throw std::runtime_error("closed transport must be destroyed exactly once");
    }
    // Components remove registrations when destroyed; config remains usable.
    config.shutdown();

    glooxd::ConnectionCompression compression(nullptr, log);
    if (compression.recv(0) != gloox::ConnNotConnected)
      throw std::runtime_error("compression must reject a missing transport");
    std::cout << "Stream lifecycle checks passed.\n";
    return 0;
  }
  catch (const std::exception& error)
  {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
