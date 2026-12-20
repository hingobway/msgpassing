#pragma once

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "civetweb.h"

#include "protos/base/v1/envelope.pb.h"
#include "util/log.h"

#define WSS ws_server_t::the()

class ws_server_t;

// a handler receives the parsed envelope and replies through ws_server_t::the(),
// which sends to every connected client
using ws_handler_t = std::function<void(const base::v1::Envelope &envelope)>;

struct rpc_error_t
{
    std::string code;
    std::string detail;
};

inline rpc_error_t msg_error(std::string code, std::string detail = {})
{
    return {std::move(code), std::move(detail)};
}

template <typename Rep> class rpc_result_t
{
  public:
    rpc_result_t(Rep rep) : value_{std::move(rep)}
    {
    }
    rpc_result_t(rpc_error_t error) : value_{std::move(error)}
    {
    }

    bool is_error() const
    {
        return std::holds_alternative<rpc_error_t>(value_);
    }
    const Rep &rep() const
    {
        return std::get<Rep>(value_);
    }
    const rpc_error_t &error() const
    {
        return std::get<rpc_error_t>(value_);
    }

  private:
    std::variant<Rep, rpc_error_t> value_;
};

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

    // notification handler as a member function
    template <typename Class>
    void on(base::v1::Envelope::MsgCase msg_case, Class &instance, void (Class::*handler)(const base::v1::Envelope &));

    // req/rep handler; validates the case pair against descriptors and replies
    //   with each result using the request's id as reply_to. 
    // the deduced forms cover free functions, member functions, and lambdas; 
    //   the std::function forms are for when deduction cannot read the 
    //   signature, like a generic lambda. 
    // each form also accepts a handler taking the request envelope as a second argument
    template <typename Req, typename Rep>
    void rpc(base::v1::Envelope::MsgCase msg_case, std::function<rpc_result_t<Rep>(const Req &)> handler);
    template <typename Req, typename Rep>
    void rpc(base::v1::Envelope::MsgCase msg_case,
             std::function<rpc_result_t<Rep>(const Req &, const base::v1::Envelope &)> handler);
    template <typename Req, typename Rep>
    void rpc(base::v1::Envelope::MsgCase msg_case, rpc_result_t<Rep> (*handler)(const Req &));
    template <typename Req, typename Rep>
    void rpc(base::v1::Envelope::MsgCase msg_case,
             rpc_result_t<Rep> (*handler)(const Req &, const base::v1::Envelope &));
    template <typename Class, typename Req, typename Rep>
    void rpc(base::v1::Envelope::MsgCase msg_case, Class &instance, rpc_result_t<Rep> (Class::*handler)(const Req &));
    template <typename Class, typename Req, typename Rep>
    void rpc(base::v1::Envelope::MsgCase msg_case, Class &instance,
             rpc_result_t<Rep> (Class::*handler)(const Req &, const base::v1::Envelope &));
    template <typename Handler> void rpc(base::v1::Envelope::MsgCase msg_case, Handler &&handler);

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

    template <typename Req, typename Rep>
    void rpc_register(base::v1::Envelope::MsgCase msg_case,
                      std::function<rpc_result_t<Rep>(const Req &, const base::v1::Envelope &)> handler);

    template <typename Handler, typename Req, typename Rep>
    void rpc_call_operator(base::v1::Envelope::MsgCase msg_case, Handler &&handler,
                           rpc_result_t<Rep> (std::remove_reference_t<Handler>::*)(const Req &) const);
    template <typename Handler, typename Req, typename Rep>
    void rpc_call_operator(base::v1::Envelope::MsgCase msg_case, Handler &&handler,
                           rpc_result_t<Rep> (std::remove_reference_t<Handler>::*)(const Req &));
    template <typename Handler, typename Req, typename Rep>
    void rpc_call_operator(base::v1::Envelope::MsgCase msg_case, Handler &&handler,
                           rpc_result_t<Rep> (std::remove_reference_t<Handler>::*)(const Req &,
                                                                                   const base::v1::Envelope &) const);
    template <typename Handler, typename Req, typename Rep>
    void rpc_call_operator(base::v1::Envelope::MsgCase msg_case, Handler &&handler,
                           rpc_result_t<Rep> (std::remove_reference_t<Handler>::*)(const Req &,
                                                                                   const base::v1::Envelope &));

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

template <typename Class>
void ws_server_t::on(base::v1::Envelope::MsgCase msg_case, Class &instance,
                     void (Class::*handler)(const base::v1::Envelope &))
{
    on(msg_case, [&instance, handler](const base::v1::Envelope &envelope) { (instance.*handler)(envelope); });
}

// the deduced rpc forms funnel into rpc_register, the only place that touches
// descriptors and the handler registry; one-argument handlers are wrapped to
// drop the envelope
template <typename Req, typename Rep>
void ws_server_t::rpc(base::v1::Envelope::MsgCase msg_case, std::function<rpc_result_t<Rep>(const Req &)> handler)
{
    rpc_register<Req, Rep>(
        msg_case, [handler = std::move(handler)](const Req &req, const base::v1::Envelope &) { return handler(req); });
}

template <typename Req, typename Rep>
void ws_server_t::rpc(base::v1::Envelope::MsgCase msg_case,
                      std::function<rpc_result_t<Rep>(const Req &, const base::v1::Envelope &)> handler)
{
    rpc_register<Req, Rep>(msg_case, std::move(handler));
}

template <typename Req, typename Rep>
void ws_server_t::rpc(base::v1::Envelope::MsgCase msg_case, rpc_result_t<Rep> (*handler)(const Req &))
{
    rpc_register<Req, Rep>(msg_case, [handler](const Req &req, const base::v1::Envelope &) { return handler(req); });
}

template <typename Req, typename Rep>
void ws_server_t::rpc(base::v1::Envelope::MsgCase msg_case,
                      rpc_result_t<Rep> (*handler)(const Req &, const base::v1::Envelope &))
{
    rpc_register<Req, Rep>(msg_case, handler);
}

template <typename Class, typename Req, typename Rep>
void ws_server_t::rpc(base::v1::Envelope::MsgCase msg_case, Class &instance,
                      rpc_result_t<Rep> (Class::*handler)(const Req &))
{
    rpc_register<Req, Rep>(msg_case, [&instance, handler](const Req &req, const base::v1::Envelope &) {
        return (instance.*handler)(req);
    });
}

template <typename Class, typename Req, typename Rep>
void ws_server_t::rpc(base::v1::Envelope::MsgCase msg_case, Class &instance,
                      rpc_result_t<Rep> (Class::*handler)(const Req &, const base::v1::Envelope &))
{
    rpc_register<Req, Rep>(msg_case, [&instance, handler](const Req &req, const base::v1::Envelope &envelope) {
        return (instance.*handler)(req, envelope);
    });
}

template <typename Handler> void ws_server_t::rpc(base::v1::Envelope::MsgCase msg_case, Handler &&handler)
{
    using raw_t = std::remove_reference_t<Handler>;
    rpc_call_operator(msg_case, std::forward<Handler>(handler), &raw_t::operator());
}

template <typename Handler, typename Req, typename Rep>
void ws_server_t::rpc_call_operator(base::v1::Envelope::MsgCase msg_case, Handler &&handler,
                                    rpc_result_t<Rep> (std::remove_reference_t<Handler>::*)(const Req &) const)
{
    rpc_register<Req, Rep>(msg_case, [handler = std::forward<Handler>(handler)](
                                         const Req &req, const base::v1::Envelope &) mutable { return handler(req); });
}

template <typename Handler, typename Req, typename Rep>
void ws_server_t::rpc_call_operator(base::v1::Envelope::MsgCase msg_case, Handler &&handler,
                                    rpc_result_t<Rep> (std::remove_reference_t<Handler>::*)(const Req &))
{
    rpc_register<Req, Rep>(msg_case, [handler = std::forward<Handler>(handler)](
                                         const Req &req, const base::v1::Envelope &) mutable { return handler(req); });
}

template <typename Handler, typename Req, typename Rep>
void ws_server_t::rpc_call_operator(base::v1::Envelope::MsgCase msg_case, Handler &&handler,
                                    rpc_result_t<Rep> (std::remove_reference_t<Handler>::*)(const Req &,
                                                                                            const base::v1::Envelope &)
                                        const)
{
    rpc_register<Req, Rep>(msg_case, std::forward<Handler>(handler));
}

template <typename Handler, typename Req, typename Rep>
void ws_server_t::rpc_call_operator(base::v1::Envelope::MsgCase msg_case, Handler &&handler,
                                    rpc_result_t<Rep> (std::remove_reference_t<Handler>::*)(const Req &,
                                                                                            const base::v1::Envelope &))
{
    rpc_register<Req, Rep>(msg_case, std::forward<Handler>(handler));
}

template <typename Req, typename Rep>
void ws_server_t::rpc_register(base::v1::Envelope::MsgCase msg_case,
                               std::function<rpc_result_t<Rep>(const Req &, const base::v1::Envelope &)> handler)
{
    const auto *envelope_desc = base::v1::Envelope::descriptor();
    const auto *req_field = envelope_desc->FindFieldByNumber(static_cast<int>(msg_case));
    if (!req_field || !req_field->message_type() || req_field->message_type()->name() != Req::descriptor()->name())
    {
        LOGF("rpc registration rejected: case {} does not match request {}", static_cast<int>(msg_case),
             Req::descriptor()->name());
        return;
    }

    const auto *msg_oneof = envelope_desc->FindOneofByName("msg");
    const google::protobuf::FieldDescriptor *rep_field = nullptr;
    if (msg_oneof)
    {
        for (int i = 0; i < msg_oneof->field_count(); ++i)
        {
            const auto *field = msg_oneof->field(i);
            if (field->message_type() && field->message_type()->name() == Rep::descriptor()->name())
            {
                rep_field = field;
                break;
            }
        }
    }
    if (!rep_field)
    {
        LOGF("rpc registration rejected: no reply field for {}", Rep::descriptor()->name());
        return;
    }

    on(msg_case, [this, handler = std::move(handler), req_field, rep_field](const base::v1::Envelope &envelope) {
        const auto &request_message = base::v1::Envelope::GetReflection()->GetMessage(envelope, req_field);
        const auto &req = static_cast<const Req &>(request_message);
        const rpc_result_t<Rep> result = handler(req, envelope);

        base::v1::Envelope out;
        out.set_reply_to(envelope.id());
        if (result.is_error())
        {
            auto *error = out.mutable_error();
            error->set_code(result.error().code);
            error->set_detail(result.error().detail);
        }
        else
        {
            auto *rep = static_cast<Rep *>(base::v1::Envelope::GetReflection()->MutableMessage(&out, rep_field));
            *rep = result.rep();
        }
        static_cast<void>(send(out));
    });
}
