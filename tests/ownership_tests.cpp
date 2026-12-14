#include <gloox/eventdispatcher.h>
#include <gloox/eventhandler.h>
#include <gloox/logsink.h>
#include <gloox/pubsubitem.h>
#include <gloox/tag.h>
#include <gloox/tlsdefault.h>
#include <glooxd/semafore.h>

#include <atomic>
#include <type_traits>
#include <gloox/connectiontls.h>
#include <gloox/connectionhttpproxy.h>
#include <gloox/connectionsocks5proxy.h>
#include <gloox/compressiondefault.h>

static_assert(!std::is_copy_constructible_v<gloox::ConnectionTLS>);
static_assert(!std::is_copy_constructible_v<gloox::ConnectionHTTPProxy>);
static_assert(!std::is_copy_constructible_v<gloox::ConnectionSOCKS5Proxy>);
static_assert(!std::is_copy_constructible_v<gloox::CompressionDefault>);
static_assert(!std::is_copy_constructible_v<gloox::TLSDefault>);
#include <iostream>
#include <stdexcept>
#include <thread>

namespace
{
  void require(bool condition, const char* message)
  {
    if (!condition)
      throw std::runtime_error(message);
  }

  class EventRecorder : public gloox::EventHandler
  {
  public:
    explicit EventRecorder(gloox::EventDispatcher& dispatcher) : dispatcher(dispatcher) {}
    void handleEvent(const gloox::Event&) override
    {
      ++calls;
      dispatcher.removeEventHandler(this);
    }
    gloox::EventDispatcher& dispatcher;
    int calls = 0;
  };

  class LogRecorder : public gloox::LogHandler
  {
  public:
    explicit LogRecorder(gloox::LogSink& sink) : sink(sink) {}
    void handleLog(gloox::LogLevel, gloox::LogArea, const std::string&) override
    {
      ++calls;
      sink.removeLogHandler(this);
    }
    gloox::LogSink& sink;
    int calls = 0;
  };

  void testPayloadOwnership()
  {
    gloox::PubSub::Item first;
    first.setPayload(new gloox::Tag("payload", "original"));
    gloox::PubSub::Item second;
    second.setPayload(new gloox::Tag("old"));
    second = first;
    require(first.payload() != second.payload(), "assignment must clone payload");
    first.setPayload(new gloox::Tag("replacement"));
    require(second.payload()->cdata() == "original", "assigned payload must be independent");
    second = second;
    require(second.payload()->cdata() == "original", "self assignment must preserve payload");
  }

  void testNotifications()
  {
    gloox::EventDispatcher dispatcher;
    EventRecorder eventHandler(dispatcher);
    dispatcher.registerEventHandler(&eventHandler, "request");
    dispatcher.registerEventHandler(&eventHandler, "request");
    dispatcher.dispatch(gloox::Event(gloox::Event::PingPong), "request", false);
    require(eventHandler.calls == 1, "removed event registrations must not fire again");

    dispatcher.registerEventHandler(&eventHandler, "once");
    dispatcher.dispatch(gloox::Event(gloox::Event::PingPong), "once", true);
    dispatcher.dispatch(gloox::Event(gloox::Event::PingPong), "once", true);
    require(eventHandler.calls == 2, "one-shot event must be delivered once");

    gloox::LogSink sink;
    LogRecorder logHandler(sink);
    sink.registerLogHandler(gloox::LogLevelDebug, gloox::LogAreaAll, &logHandler);
    sink.dbg(gloox::LogAreaUser, "first");
    sink.dbg(gloox::LogAreaUser, "second");
    require(logHandler.calls == 1, "log handler removal must take effect");
  }

  void testSemaphore()
  {
    glooxd::util::Semaphore semaphore(1);
    require(semaphore.trywait(), "semaphore must respect initial count");
    require(!semaphore.trywait(), "empty semaphore must not acquire");
    std::atomic<bool> complete{false};
    std::thread worker(
        [&]
        {
          semaphore.wait();
          complete = true;
        });
    semaphore.post();
    worker.join();
    require(complete, "posting must wake a waiter");
  }

  void testTLSLifetime()
  {
    // Construct/destruct before init, and release/reinitialize resources repeatedly.
    gloox::TLSDefault unused(nullptr, "localhost");
    gloox::TLSDefault initialized(nullptr, "localhost");
    require(initialized.init("", "", {}), "TLS initialization must succeed");
    initialized.cleanup();
    initialized.cleanup();
    require(initialized.init("", "", {}), "TLS reinitialization must succeed");
  }
} // namespace

int main()
{
  try
  {
    testPayloadOwnership();
    testNotifications();
    testSemaphore();
    testTLSLifetime();
    std::cout << "All ownership and lifecycle checks passed.\n";
    return 0;
  }
  catch (const std::exception& error)
  {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
