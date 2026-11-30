#include "demo.h"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <stop_token>
#include <string_view>
#include <thread>

#include "protos/base/v1/envelope.pb.h"
#include "util/log.h"
#include "ws.h"

namespace
{

constexpr std::chrono::seconds TICK_INTERVAL{5};

uint64_t now_ms()
{
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

void handle_ping(const base::v1::Envelope &envelope)
{
    base::v1::Envelope reply;
    auto &msg = *reply.mutable_pong();
    msg.set_ping_sent_at_ms(envelope.ping().sent_at_ms());
    msg.set_sent_at_ms(now_ms());
    static_cast<void>(WSS.send(reply));
}

void handle_echo_request(const base::v1::Envelope &envelope)
{
    const auto &request = envelope.echo_request();

    base::v1::Envelope reply;
    auto &msg = *reply.mutable_echo_response();
    msg.set_text(request.text());
    msg.set_request_sent_at_ms(request.sent_at_ms());
    msg.set_sent_at_ms(now_ms());
    static_cast<void>(WSS.send(reply));
}

// the demo's tap: mirrors the frontend's useAnyMessage, showing every inbound
// envelope regardless of whether a case handler is registered
void log_inbound(const base::v1::Envelope &envelope)
{
    const auto *field = base::v1::Envelope::descriptor()->FindFieldByNumber(static_cast<int>(envelope.msg_case()));
    auto field_name = field != nullptr ? field->name() : std::string_view{"MSG_NOT_SET"};

    LOGF("received envelope case `{}`", field_name);
}

void time_tick_loop(std::stop_token stop_token)
{
    std::mutex mutex;
    std::condition_variable_any cv;
    std::unique_lock lock{mutex};

    // wait_for only reports its predicate, so cancellation has to be read there
    while (!cv.wait_for(lock, stop_token, TICK_INTERVAL, [&stop_token] { return stop_token.stop_requested(); }))
    {
        base::v1::Envelope envelope;
        auto &msg = *envelope.mutable_time_tick();
        msg.set_sent_at_ms(now_ms());
        static_cast<void>(WSS.send(envelope));
    }
}

} // namespace

std::jthread start_demo()
{
    auto &server = ws_server_t::the();

    server.on(base::v1::Envelope::kPing, handle_ping);
    server.on(base::v1::Envelope::kEchoRequest, handle_echo_request);
    server.on_any(log_inbound);

    return std::jthread{time_tick_loop};
}
