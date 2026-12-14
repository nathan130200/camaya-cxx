#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace tutorial
{
  // Private transport format, not standard XMPP. Both fields are unsigned big endian.
  // totalBytes includes this 8-byte header; xmlBytes counts UTF-8 payload bytes only.
  inline constexpr std::uint32_t HeaderBytes = 8;
  inline constexpr std::uint32_t MaxXmlBytes = 1024 * 1024;

  inline std::uint32_t readU32(const unsigned char* bytes)
  {
    return (std::uint32_t{bytes[0]} << 24) | (std::uint32_t{bytes[1]} << 16) |
           (std::uint32_t{bytes[2]} << 8) | std::uint32_t{bytes[3]};
  }

  inline void appendU32(std::string& output, std::uint32_t value)
  {
    for (int shift : {24, 16, 8, 0})
      output.push_back(static_cast<char>((value >> shift) & 0xff));
  }

  inline std::string encodeXml(std::string_view xml)
  {
    if (xml.empty() || xml.size() > MaxXmlBytes)
      throw std::length_error("XML frame payload outside allowed range");
    const auto length = static_cast<std::uint32_t>(xml.size());
    std::string frame;
    frame.reserve(HeaderBytes + length);
    appendU32(frame, HeaderBytes + length);
    appendU32(frame, length);
    frame.append(xml.data(), xml.size());
    return frame;
  }

  class XmlFrames
  {
  public:
    // Single thread, no callback reentry. Keep this decoder alive until feed returns.
    template <typename OnXml> bool feed(std::string_view bytes, OnXml&& onXml)
    {
      if (failed_)
        return false;
      while (!bytes.empty())
      {
        if (headerUsed_ < HeaderBytes)
        {
          const auto count = std::min(bytes.size(), HeaderBytes - headerUsed_);
          std::copy_n(reinterpret_cast<const unsigned char*>(bytes.data()), count,
                      header_.data() + headerUsed_);
          headerUsed_ += count;
          bytes.remove_prefix(count);
          if (headerUsed_ < HeaderBytes)
            continue;
          const std::uint32_t total = readU32(header_.data());
          const std::uint32_t xml = readU32(header_.data() + 4);
          // Subtract only after checking total >= header length; never trust total + size.
          if (total < HeaderBytes || xml == 0 || xml > MaxXmlBytes || total - HeaderBytes != xml)
          {
            failed_ = true;
            return false;
          }
          expected_ = xml;
          payload_.reserve(expected_); // Validated before allocating.
        }

        const auto count = std::min(bytes.size(), expected_ - payload_.size());
        payload_.append(bytes.data(), count);
        bytes.remove_prefix(count);
        if (payload_.size() == expected_)
        {
          std::string xml = std::move(payload_);
          payload_.clear();
          headerUsed_ = 0;
          expected_ = 0;
          onXml(std::move(xml));
        }
      }
      return true;
    }

    bool completeAtEof() const
    {
      return !failed_ && headerUsed_ == 0 && payload_.empty();
    }

  private:
    std::array<unsigned char, HeaderBytes> header_{};
    std::size_t headerUsed_ = 0;
    std::size_t expected_ = 0;
    std::string payload_;
    bool failed_ = false;
  };
} // namespace tutorial
