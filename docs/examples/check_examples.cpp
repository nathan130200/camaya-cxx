#include "protocol_handlers.h"
#include "server_protocol_checks.h"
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
  tutorial::checkServerProtocols();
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

  std::cout << "Client handlers, server payloads, and conference routing checks passed.\n";
}
