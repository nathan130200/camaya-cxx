/*
  Copyright (c) 2009-2013 by Jakob Schroeter <js@camaya.net>
  This file is part of the glooxd library. http://camaya.net/glooxd

  This software is distributed under a license. The full license
  agreement can be found in the file LICENSE in this distribution.
  This software may not be copied, modified, sold or distributed
  other than expressed in the named license agreement.

  This software is distributed without any warranty.
*/

#include "certificategenerator.h"
#include "config.h"

#include <cstdio>
#include <limits>
#include <memory>
#ifdef HAVE_OPENSSL
#include <openssl/pem.h>
#include <openssl/x509.h>
#endif

namespace glooxd
{
  namespace util
  {
    bool generateCertificate(const std::string& domain, const std::string& key,
                             const std::string& path, int bits, int days, int serial)
    {
      constexpr long secondsPerDay = 86400;
      if (domain.empty() || key.empty() || path.empty() || bits < 1024 || days < 0 || serial <= 0 ||
          days > std::numeric_limits<long>::max() / secondsPerDay)
        return false;

#ifdef HAVE_OPENSSL
      using Bio = std::unique_ptr<BIO, decltype(&BIO_free)>;
      Bio input(BIO_new_file(key.c_str(), "rb"), &BIO_free);
      if (!input)
        return false;

      std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> privateKey(
          PEM_read_bio_PrivateKey(input.get(), nullptr, nullptr, nullptr), &EVP_PKEY_free);
      std::unique_ptr<X509, decltype(&X509_free)> certificate(X509_new(), &X509_free);
      if (!privateKey || !certificate)
        return false;

      X509* value = certificate.get();
      if (X509_set_version(value, 2) != 1 ||
          ASN1_INTEGER_set(X509_get_serialNumber(value), serial) != 1 ||
          !X509_gmtime_adj(X509_getm_notBefore(value), 0) ||
          !X509_gmtime_adj(X509_getm_notAfter(value), secondsPerDay * days) ||
          X509_set_pubkey(value, privateKey.get()) != 1)
        return false;

      X509_NAME* name = X509_get_subject_name(value);
      if (!name ||
          X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_UTF8,
                                     reinterpret_cast<const unsigned char*>(domain.c_str()), -1, -1,
                                     0) != 1 ||
          X509_set_issuer_name(value, name) != 1 ||
          X509_sign(value, privateKey.get(), EVP_sha256()) <= 0)
        return false;

      Bio output(BIO_new_file(path.c_str(), "wb"), &BIO_free);
      if (!output || PEM_write_bio_X509(output.get(), value) != 1)
        return false;
      return BIO_flush(output.get()) == 1;
#else
      return false;
#endif
    }
  } // namespace util
} // namespace glooxd
