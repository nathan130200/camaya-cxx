#include "protocol_handlers.h"
#include "xml_frames.h"
#include "application_framing_checks.h"
#include <gloox/client.h>
#include <glooxd/sm.h>
#include <glooxd/router.h>
#include <glooxd/configmanager.h>
#include <stdexcept>
#include <vector>

void require(bool value)
{
  if (!value)
    throw std::runtime_error("tutorial example check failed");
}

int main()
{
  tutorial::checkApplicationFraming();
  const tutorial::Stats original(std::uint32_t{42});
  std::unique_ptr<gloox::Tag> tag(original.tag());
  const tutorial::Stats parsed(tag.get());
  require(parsed.valid() && parsed.hasUsers() && parsed.users() == 42);

  gloox::Client client(gloox::JID("example@warface"), "example-only");
  {
    tutorial::ClientProtocol protocol(client);
    protocol.attach(); // No connect(): this check does not use the network.
  }

  gloox::LogSink log;
  glooxd::ConfigManager config(log);
  glooxd::Router router(config, log);
  glooxd::SM sessions(router, config, log, nullptr);
  auto plugin = std::make_unique<tutorial::StatsPlugin>(sessions, router);
  gloox::Tag request("iq");
  request.addAttribute("type", "get");
  request.addAttribute("id", "test-1");
  request.addAttribute("from", "example@warface/desktop");
  request.addAttribute("to", "warface");
  request.addChild(tutorial::Stats().tag());
  require(request.findTag(plugin->filterString()) == &request);
  require(plugin->handleTag(&request));
  sessions.addPlugin(plugin.release());

  const std::string xml = "<notice xmlns='urn:camaya:example:notice:1'>hi</notice>";
  const std::string frame = tutorial::encodeXml(xml);
  tutorial::XmlFrames decoder;
  std::vector<std::string> received;
  const auto collect = [&](std::string body) { received.push_back(std::move(body)); };
  for (char byte : frame)
    require(decoder.feed(std::string_view(&byte, 1), collect));
  require(decoder.feed(frame + frame, collect));
  require(received == std::vector<std::string>({xml, xml, xml}));
  require(decoder.completeAtEof());
  tutorial::XmlFrames partial;
  require(partial.feed(std::string_view(frame).substr(0, 3), collect));
  require(!partial.completeAtEof());
  std::cout << "Handler, plugin, and framing example checks passed.\n";
}
