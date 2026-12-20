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

void handle_ping(const base::v1::Envelope &)
{
    base::v1::Envelope packet;
    packet.mutable_pong();
    static_cast<void>(WSS.send(packet));
}

// takes the request envelope as its second argument: any rpc form may read
// the correlation id or the send timestamp this way
rpc_result_t<base::v1::EchoRep> handle_echo_req(const base::v1::EchoReq &req, const base::v1::Envelope &envelope)
{
    const auto now_ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch())
            .count();
    LOGF("echo request id {} arrived {} ms after send", envelope.id(),
         now_ms - static_cast<std::int64_t>(envelope.sent_ms()));

    base::v1::EchoRep rep;
    rep.set_text(req.text());
    return rep;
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
        envelope.mutable_time_tick();
        static_cast<void>(WSS.send(envelope));
    }
}

} // namespace

std::jthread start_demo()
{
    WSS.on(base::v1::Envelope::kPing, handle_ping);
    WSS.rpc(base::v1::Envelope::kEchoReq, handle_echo_req);
    WSS.on_any(log_inbound);

    return std::jthread{time_tick_loop};
}
