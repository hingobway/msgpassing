#include "ws.h"

#include <chrono>
#include <cstdint>
#include <format>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "util/log.h"

namespace
{

// one legitimate envelope stays far below this; the bound stops a client from
// growing the reassembly buffer without limit
constexpr size_t MAX_MESSAGE_BYTES = 4 * 1024 * 1024;

uint64_t now_ms()
{
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

} // namespace

ws_server_t &ws_server_t::the()
{
    // main creates the instance first, so everything else finds it ready; the
    // destructor at process exit is a stop() safety net behind the normal one
    static ws_server_t server;
    return server;
}

ws_server_t::~ws_server_t()
{
    stop();
}

void ws_server_t::on(base::v1::Envelope::MsgCase msg_case, ws_handler_t handler)
{
    std::scoped_lock lock{handler_mutex_};
    if (handlers_.contains(msg_case))
    {
        LOGF("replacing handler for case {}", static_cast<int>(msg_case));
    }
    handlers_[msg_case] = std::move(handler);
}

void ws_server_t::on_any(ws_handler_t tap)
{
    // no removal api: a tap lives for the rest of the process
    std::scoped_lock lock{handler_mutex_};
    taps_.push_back(std::move(tap));
}

size_t ws_server_t::send(const base::v1::Envelope &envelope)
{
    // an unset envelope has no payload, and civetweb would still send a frame header
    // for it and report those 2 bytes as written
    if (envelope.msg_case() == base::v1::Envelope::MSG_NOT_SET)
    {
        LOGF("failed to send envelope: no message set");
        return 0;
    }

    base::v1::Envelope stamped = envelope;
    stamped.set_sent_ms(now_ms());

    std::string bytes(stamped.ByteSizeLong(), '\0');
    if (!stamped.SerializeToArray(bytes.data(), static_cast<int>(bytes.size())))
    {
        LOGF("failed to serialize envelope case {}", static_cast<int>(stamped.msg_case()));
        return 0;
    }

    std::vector<mg_connection *> conns;
    {
        std::scoped_lock lock{pool_mutex_};
        conns.reserve(pool_.size());
        for (const auto &entry : pool_)
            conns.push_back(entry.first);
    }

    size_t sent = 0;
    for (auto *conn : conns)
    {
        auto state = connection_state(conn);
        if (!state) continue;

        std::scoped_lock lock{state->write_mutex};
        if (state->closed) continue;

        const int written = mg_websocket_write(conn, MG_WEBSOCKET_OPCODE_BINARY, bytes.data(), bytes.size());
        if (written == static_cast<int>(bytes.size())) ++sent;
    }
    return sent;
}

void ws_server_t::start(uint16_t port)
{
    {
        // stop() latches the flag, so a reused server has to clear it before waiting
        std::scoped_lock lock{run_mutex_};
        stop_requested_ = false;
    }

    mg_init_library(0);

    // clang-format off
    std::vector<std::string> options = {
        "listening_ports",            std::format("{}", port),
        "enable_websocket_ping_pong", "no",

        // cors
        "access_control_allow_headers", "*",
        "access_control_allow_methods", "*",
        "access_control_allow_origin",  "*",
    };
    // clang-format on

    // civetweb wants a null-terminated array of borrowed option strings
    std::vector<const char *> option_pointers;
    option_pointers.reserve(options.size() + 1);
    for (const auto &option : options)
        option_pointers.push_back(option.c_str());
    option_pointers.push_back(nullptr);

    struct mg_init_data init_data = {};
    init_data.configuration_options = option_pointers.data();

    // this is where a failed bind lands; no exceptions on this path
    char error_text[256] = {};
    struct mg_error_data error_data = {};
    error_data.text = error_text;
    error_data.text_buffer_size = sizeof(error_text);

    ctx_ = mg_start2(&init_data, &error_data);
    if (!ctx_)
    {
        // a busy port is routine in the dev loop; leave the library balanced and let
        // main exit instead of terminating
        LOGF("failed to start websocket server: {}", error_text);
        mg_exit_library();
        return;
    }

    mg_set_websocket_handler(ctx_, "/ws", ws_connect_cb, ws_ready_cb, ws_data_cb, ws_close_cb, this);

    // only the server knows the port once 0 has been resolved to an ephemeral one
    struct mg_server_port port_info = {};
    if (mg_get_server_ports(ctx_, 1, &port_info) > 0)
    {
        LOGF("civetweb websocket listening on port {}", port_info.port);
    }
    else
    {
        LOGF("civetweb websocket listening, but its port could not be read back");
    }

    {
        std::unique_lock lock{run_mutex_};
        run_cv_.wait(lock, [this] { return stop_requested_; });
    }

    // joins the civetweb threads and drains the pool through ws_close_cb
    mg_stop(ctx_);
    ctx_ = nullptr;
    mg_exit_library();
}

void ws_server_t::stop()
{
    {
        std::scoped_lock lock{run_mutex_};
        stop_requested_ = true;
    }
    run_cv_.notify_all();
}

int ws_server_t::ws_connect_cb(const struct mg_connection *, void *)
{
    // civetweb reads 0 as "continue with the handshake"
    return 0;
}

void ws_server_t::ws_ready_cb(struct mg_connection *conn, void *cbdata)
{
    auto &server = *static_cast<ws_server_t *>(cbdata);

    size_t live = 0;
    {
        std::scoped_lock lock{server.pool_mutex_};
        server.pool_[conn] = std::make_shared<conn_state_t>();
        live = server.pool_.size();
    }
    LOGF("websocket connection opened: {} live", live);
}

int ws_server_t::ws_data_cb(struct mg_connection *conn, int bits, char *data, size_t data_len, void *cbdata)
{
    auto &server = *static_cast<ws_server_t *>(cbdata);

    const int opcode = bits & 0x0F;
    if (opcode == MG_WEBSOCKET_OPCODE_CONNECTION_CLOSE) return 0;

    // control frames can arrive between fragments, so they must be handled before
    // the reassembly state is touched
    if (opcode == MG_WEBSOCKET_OPCODE_PING)
    {
        // an empty ping gets an empty pong
        mg_websocket_write(conn, MG_WEBSOCKET_OPCODE_PONG, data ? data : "", data ? data_len : 0);
        return 1;
    }
    if (opcode == MG_WEBSOCKET_OPCODE_PONG) return 1;

    auto state = server.connection_state(conn);
    if (!state) return 1;

    // a fragment carries the opcode of the message it belongs to; continuations do not
    if (opcode != MG_WEBSOCKET_OPCODE_CONTINUATION) state->fragment_opcode = opcode;

    if (state->fragment_data.size() + data_len > MAX_MESSAGE_BYTES)
    {
        LOGF("dropping websocket connection: message exceeds {} bytes", MAX_MESSAGE_BYTES);
        state->fragment_data.clear();
        state->fragment_opcode = MG_WEBSOCKET_OPCODE_CONTINUATION;
        return 0;
    }

    if (data && data_len > 0) state->fragment_data.append(data, data_len);

    const bool is_final_fragment = bits & 0x80;
    if (!is_final_fragment) return 1;

    const std::string payload = std::move(state->fragment_data);
    const int message_opcode = state->fragment_opcode;
    state->fragment_opcode = MG_WEBSOCKET_OPCODE_CONTINUATION;

    if (message_opcode != MG_WEBSOCKET_OPCODE_BINARY)
    {
        LOGF("dropping websocket message: opcode {} is not binary", message_opcode);
        return 1;
    }

    base::v1::Envelope envelope;
    if (!envelope.ParseFromArray(payload.data(), static_cast<int>(payload.size())))
    {
        LOGF("dropping websocket message: {} bytes do not parse as an envelope", payload.size());
        return 1;
    }

    server.dispatch(envelope);
    return 1;
}

void ws_server_t::ws_close_cb(const struct mg_connection *conn, void *cbdata)
{
    auto &server = *static_cast<ws_server_t *>(cbdata);
    auto *connection = const_cast<mg_connection *>(conn);

    std::shared_ptr<conn_state_t> state;
    {
        std::scoped_lock lock{server.pool_mutex_};
        auto it = server.pool_.find(connection);
        if (it == server.pool_.end()) return;
        state = it->second;
    }

    // an in-flight write must finish before civetweb frees the connection
    std::scoped_lock state_lock{state->write_mutex};
    state->closed = true;

    size_t live = 0;
    {
        std::scoped_lock lock{server.pool_mutex_};
        server.pool_.erase(connection);
        live = server.pool_.size();
    }
    LOGF("websocket connection closed: {} live", live);
}

std::shared_ptr<ws_server_t::conn_state_t> ws_server_t::connection_state(mg_connection *conn) const
{
    std::scoped_lock lock{pool_mutex_};
    auto it = pool_.find(conn);
    return it == pool_.end() ? nullptr : it->second;
}

void ws_server_t::dispatch(const base::v1::Envelope &envelope)
{
    const auto msg_case = envelope.msg_case();

    // copied out so taps and handlers run with no lock held
    std::vector<ws_handler_t> taps;
    ws_handler_t handler;
    {
        std::scoped_lock lock{handler_mutex_};
        taps = taps_;
        auto it = handlers_.find(msg_case);
        if (it != handlers_.end()) handler = it->second;
    }

    for (const auto &tap : taps)
        tap(envelope);

    if (!handler)
    {
        LOGF("dropping envelope: no handler registered for case {}", static_cast<int>(msg_case));
        return;
    }

    handler(envelope);
}
