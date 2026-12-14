#include "simpleserver.h"
#include <exception>
#include <iostream>

int main()
{
  try
  {
    SimpleServer server;
    return 0;
  }
  catch (const std::exception& error)
  {
    std::cerr << "Server stopped: " << error.what() << '\n';
    return 1;
  }
}
