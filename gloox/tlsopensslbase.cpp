/*
  Copyright (c) 2009-2023 by Jakob Schröter <js@camaya.net>
  This file is part of the gloox library. http://camaya.net/gloox

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/

#include "tlsopensslbase.h"

#ifdef HAVE_OPENSSL

#include <algorithm>
#include "mutexguard.h"
#include <stdexcept>
#include <new>
#include <limits>
#include <cctype>
#include <ctime>
#include <cstdlib>

#include <openssl/err.h>
#include <openssl/x509v3.h>

#ifndef OPENSSL_NO_COMP
#include <openssl/comp.h>
#endif

#include <string.h>

namespace gloox
{

  OpenSSLBase::OpenSSLBase(TLSHandler* th, const std::string& server)
      : TLSBase(th, server), m_ssl(0), m_ctx(0), m_ibio(0), m_nbio(0), m_buf(0), m_bufsize(17000)
  {
    m_buf = static_cast<char*>(calloc(m_bufsize + 1, sizeof(char)));
    if (!m_buf)
      throw std::bad_alloc();
  }

  OpenSSLBase::~OpenSSLBase()
  {
    m_handler = 0;
    free(m_buf);

    cleanup();
  }

  bool OpenSSLBase::init(const std::string& clientKey, const std::string& clientCerts,
                         const StringList& cacerts)
  {
    cleanup();
    struct InitializationGuard
    {
      OpenSSLBase& backend;
      bool committed = false;
      ~InitializationGuard()
      {
        if (!committed)
          backend.cleanup();
      }
    } guard{*this};
    if (!setType()) //inits m_ctx
      return false;

    setClientCert(clientKey, clientCerts);
    if ((!clientKey.empty() || !clientCerts.empty()) &&
        (clientKey.empty() || clientCerts.empty() || SSL_CTX_check_private_key(m_ctx) != 1))
    {
      cleanup();
      return false;
    }
    setCACerts(cacerts);

    if (!SSL_CTX_set_cipher_list(m_ctx, "HIGH:MEDIUM:AES:@STRENGTH"))
      return false;

    m_ssl = SSL_new(m_ctx);
    if (!m_ssl)
      return false;

    if (!BIO_new_bio_pair(&m_ibio, 0, &m_nbio, 0))
      return false;

    SSL_set_bio(m_ssl, m_ibio, m_ibio);
    SSL_set_mode(m_ssl, SSL_MODE_AUTO_RETRY | SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER |
                            SSL_MODE_ENABLE_PARTIAL_WRITE);

    ERR_load_crypto_strings();
    SSL_load_error_strings();

    if (!privateInit())
      return false;

    m_valid = true;
    guard.committed = true;
    return true;
  }

  bool OpenSSLBase::encrypt(const std::string& data)
  {
    m_sendBuffer += data;

    if (!m_secure)
    {
      handshake();
      return 0;
    }

    doTLSOperation(TLSWrite);
    return true;
  }

  int OpenSSLBase::decrypt(const std::string& data)
  {
    m_recvBuffer += data;

    if (!m_secure)
    {
      handshake();
      return 0;
    }

    doTLSOperation(TLSRead);
    return true;
  }

  void OpenSSLBase::setCACerts(const StringList& cacerts)
  {
    m_cacerts = cacerts;
    if (!m_ctx)
      return;

    if (m_cacerts.empty())
      SSL_CTX_set_default_verify_paths(m_ctx);

    StringList::const_iterator it = m_cacerts.begin();
    for (; it != m_cacerts.end(); ++it)
      SSL_CTX_load_verify_locations(m_ctx, (*it).c_str(), 0);
  }

  void OpenSSLBase::setClientCert(const std::string& clientKey, const std::string& clientCerts)
  {
    m_clientKey = clientKey;
    m_clientCerts = clientCerts;
    if (!m_ctx)
      return;

    if (!m_clientKey.empty() && !m_clientCerts.empty())
    {
      if (SSL_CTX_use_certificate_chain_file(m_ctx, m_clientCerts.c_str()) != 1)
      {
        // FIXME
      }
      if (SSL_CTX_use_PrivateKey_file(m_ctx, m_clientKey.c_str(), SSL_FILETYPE_PEM) != 1)
      {
        // FIXME
      }
    }

    if (SSL_CTX_check_private_key(m_ctx) != 1)
    {
      // FIXME
    }
  }

  void OpenSSLBase::cleanup()
  {
    util::MutexGuard lock(m_mutex);
    SSL_free(m_ssl);
    BIO_free(m_nbio);
    SSL_CTX_free(m_ctx);
    m_ssl = 0;
    m_ctx = 0;
    m_ibio = 0;
    m_nbio = 0;
    m_recvBuffer.clear();
    m_sendBuffer.clear();
    m_secure = false;
    m_valid = false;
  }

  void OpenSSLBase::doTLSOperation(TLSOperation op)
  {
    if (!m_handler || !m_ssl || !m_nbio)
      return;

    int ret = 0;
    bool onceAgain = false;

    do
    {
      switch (op)
      {
      case TLSHandshake:
        ret = handshakeFunction();
        break;
      case TLSWrite:
        ret = SSL_write(m_ssl, m_sendBuffer.c_str(), static_cast<int>(m_sendBuffer.length()));
        break;
      case TLSRead:
        ret = SSL_read(m_ssl, m_buf, m_bufsize);
        break;
      }

      switch (SSL_get_error(m_ssl, ret))
      {
      case SSL_ERROR_WANT_READ:
      case SSL_ERROR_WANT_WRITE:
        if (!m_valid || !m_ssl)
          return;
        pushFunc();
        break;
      case SSL_ERROR_NONE:
        if (op == TLSHandshake)
          m_secure = true;
        else if (op == TLSWrite)
          m_sendBuffer.erase(0, ret);
        else if (op == TLSRead)
          m_handler->handleDecryptedData(this, std::string(m_buf, ret));
        if (!m_valid || !m_ssl)
          return;
        pushFunc();
        break;
      default:
        if (!m_secure)
          m_handler->handleHandshakeResult(this, false, m_certInfo);
        return;
        break;
      }
      if (!m_valid || !m_ssl)
        return;
      if (!onceAgain && !m_recvBuffer.length())
        onceAgain = true;
      else if (onceAgain)
        onceAgain = false;
    } while (((onceAgain || m_recvBuffer.length()) && (!m_secure || op == TLSRead)) ||
             ((op == TLSWrite) && (ret > 0)));
  }

  std::int64_t OpenSSLBase::ASN1Time2UnixTime(ASN1_TIME* value)
  {
    std::tm time{};
    if (!value || ASN1_TIME_to_tm(value, &time) != 1)
      return 0;
#ifdef _WIN32
    const auto epoch = _mkgmtime64(&time);
#else
    const auto epoch = timegm(&time);
#endif
    return epoch < 0 ? 0 : static_cast<std::int64_t>(epoch);
  }

  bool OpenSSLBase::handshake()
  {

    doTLSOperation(TLSHandshake);

    if (!m_ssl || !m_valid)
      return false;
    if (!m_secure)
      return true;

    long res = SSL_get_verify_result(m_ssl);
    if (res != X509_V_OK)
      m_certInfo.status = CertInvalid;
    else
      m_certInfo.status = CertOk;

    X509* peer = SSL_get1_peer_certificate(m_ssl);
    if (peer)
    {
      char peer_CN[256] = {};
      X509_NAME_get_text_by_NID(X509_get_issuer_name(peer), NID_commonName, peer_CN,
                                sizeof(peer_CN));
      m_certInfo.issuer.assign(peer_CN);
      peer_CN[0] = '\0';
      X509_NAME_get_text_by_NID(X509_get_subject_name(peer), NID_commonName, peer_CN,
                                sizeof(peer_CN));
      m_certInfo.server = peer_CN;
      m_certInfo.date_from = ASN1Time2UnixTime(X509_get_notBefore(peer));
      m_certInfo.date_to = ASN1Time2UnixTime(X509_get_notAfter(peer));
      std::string p(peer_CN);
      std::transform(p.begin(), p.end(), p.begin(),
                     [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

#if defined OPENSSL_VERSION_NUMBER && (OPENSSL_VERSION_NUMBER >= 0x10002000)
      res = X509_check_host(peer, m_server.c_str(), m_server.length(),
                            X509_CHECK_FLAG_MULTI_LABEL_WILDCARDS, 0);
      if (res <= 0) // 0: verification failed; -1: internal error; -2 input is malformed
        m_certInfo.status |= CertWrongPeer;
#else
      if (p != m_server)
        m_certInfo.status |= CertWrongPeer;
#endif // OPENSSL_VERSION_NUMBER >= 0x10002000

      if (ASN1_UTCTIME_cmp_time_t(X509_get_notBefore(peer), time(0)) != -1)
        m_certInfo.status |= CertNotActive;

      if (ASN1_UTCTIME_cmp_time_t(X509_get_notAfter(peer), time(0)) != 1)
        m_certInfo.status |= CertExpired;

      X509_free(peer);
    }
    else
    {
      m_certInfo.status = CertInvalid;
    }

    const char* tmp;
    tmp = SSL_get_cipher_name(m_ssl);
    if (tmp)
      m_certInfo.cipher = tmp;

    SSL_SESSION* sess = SSL_get_session(m_ssl);
    if (sess)
    {
      switch (SSL_SESSION_get_protocol_version(sess))
      {
      case TLS1_VERSION:
        m_certInfo.protocol = "TLSv1.0";
        break;
      case TLS1_1_VERSION:
        m_certInfo.protocol = "TLSv1.1";
        break;
      case TLS1_2_VERSION:
        m_certInfo.protocol = "TLSv1.2";
        break;
      case TLS1_3_VERSION:
        m_certInfo.protocol = "TLSv1.3";
        break;
      default:
        m_certInfo.protocol = "Unknown TLS version";
        break;
      }
    }

    tmp = SSL_COMP_get_name(SSL_get_current_compression(m_ssl));
    if (tmp)
      m_certInfo.compression = tmp;

    m_valid = true;

    m_handler->handleHandshakeResult(this, true, m_certInfo);
    return true;
  }

  void OpenSSLBase::pushFunc()
  {
    int wantwrite;
    size_t wantread;
    long frombio;
    long tobio;

    while (m_nbio && (wantwrite = BIO_pending(m_nbio)) > 0)
    {
      if (wantwrite > m_bufsize)
        wantwrite = m_bufsize;

      if (!wantwrite)
        break;

      frombio = BIO_read(m_nbio, m_buf, wantwrite);

      if (frombio <= 0)
        break;
      if (m_handler)
        m_handler->handleEncryptedData(this, std::string(m_buf, static_cast<size_t>(frombio)));
    }

    while (m_nbio && (wantread = BIO_ctrl_get_read_request(m_nbio)) > 0)
    {
      if (wantread > m_recvBuffer.length())
        wantread = m_recvBuffer.length();

      if (!wantread)
        break;

      tobio = BIO_write(m_nbio, m_recvBuffer.c_str(), static_cast<int>(wantread));
      if (tobio <= 0)
        break;
      m_recvBuffer.erase(0, static_cast<size_t>(tobio));
    }
  }

} // namespace gloox

#endif // HAVE_OPENSSL
