#include <gloox/compressiondefault.h>
#include <gloox/compressiondatahandler.h>
#include <gloox/config.h>
#include <iostream>
#include <stdexcept>

namespace
{
  class Recorder : public gloox::CompressionDataHandler
  {
  public:
    void handleCompressedData(const std::string& data) override
    {
      compressed += data;
    }
    void handleDecompressedData(const std::string& data) override
    {
      decompressed += data;
    }
    std::string compressed;
    std::string decompressed;
  };
} // namespace

int main()
{
  try
  {
#ifdef HAVE_ZLIB
    Recorder recorder;
    gloox::CompressionDefault compressor(&recorder);
    gloox::CompressionDefault decompressor(&recorder);
    if (!compressor.init() || !decompressor.init())
      throw std::runtime_error("compression initialization failed");
    const std::string first(40000, 'a');
    const std::string second = "subsequent stream message";
    compressor.compress(first);
    compressor.compress(second);
    for (char byte : recorder.compressed)
      decompressor.decompress(std::string(1, byte));
    if (recorder.decompressed != first + second)
      throw std::runtime_error("fragmented compression round trip failed");
    compressor.cleanup();
    compressor.cleanup();
    if (!compressor.init())
      throw std::runtime_error("compression reinitialization failed");
#else
    if (gloox::CompressionDefault::types() != 0)
      throw std::runtime_error("disabled compression must not be advertised");
#endif
    std::cout << "Compression checks passed.\n";
    return 0;
  }
  catch (const std::exception& error)
  {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
