#pragma once

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "civetweb.h"

#include "protos/base/v1/envelope.pb.h"

#define WSS ws_server_t::the()

class ws_server_t;

// a handler receives the parsed envelope and replies through ws_server_t::the(),
// which sends to every connected client
using ws_handler_t = std::function<void(const base::v1::Envelope &envelope)>;

class ws_server_t final
{
  public:
    // the process-wide server, created on first use; its destructor stops it at exit
    static ws_server_t &the();

    ws_server_t() = default;
    ~ws_server_t();

    ws_server_t(const ws_server_t &) = delete;
    ws_server_t &operator=(const ws_server_t &) = delete;

    // one handler per envelope case; registering twice warns and replaces
    void on(base::v1::Envelope::MsgCase msg_case, ws_handler_t handler);

    // observes every parsed inbound envelope before its case handler; taps cannot
    // consume or alter it, and they live for the rest of the process
    void on_any(ws_handler_t tap);

    // serializes once and writes to every connected client, returning how many got it
    [[nodiscard]] size_t send(const base::v1::Envelope &envelope);

    // listens on /ws and blocks until stop() is called; port 0 picks a free port
    void start(uint16_t port);
    void stop();

  private:
    struct conn_state_t
    {
        std::mutex write_mutex;
        std::string fragment_data;
        int fragment_opcode = MG_WEBSOCKET_OPCODE_CONTINUATION;
        bool closed = false;
    };

    // civetweb entry points; cbdata is the server, and a connection never leaves
    // this class
    static int ws_connect_cb(const struct mg_connection *conn, void *cbdata);
    static void ws_ready_cb(struct mg_connection *conn, void *cbdata);
    static int ws_data_cb(struct mg_connection *conn, int bits, char *data, size_t data_len, void *cbdata);
    static void ws_close_cb(const struct mg_connection *conn, void *cbdata);

    std::shared_ptr<conn_state_t> connection_state(mg_connection *conn) const;
    void dispatch(const base::v1::Envelope &envelope);

    struct mg_context *ctx_ = nullptr;

    mutable std::mutex pool_mutex_;
    std::unordered_map<mg_connection *, std::shared_ptr<conn_state_t>> pool_;

    std::mutex handler_mutex_;
    std::unordered_map<base::v1::Envelope::MsgCase, ws_handler_t> handlers_;
    std::vector<ws_handler_t> taps_;

    std::mutex run_mutex_;
    std::condition_variable run_cv_;
    bool stop_requested_ = false;
};
