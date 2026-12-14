#include "simpleserver.h"

int main()
{
    SSL_library_init();
    OpenSSL_add_all_algorithms();
    OpenSSL_add_all_ciphers();
    OpenSSL_add_all_digests();

    SimpleServer{};
    
    return 0;
}