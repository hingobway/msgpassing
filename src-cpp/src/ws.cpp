#include <cstdint>
#include <format>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>

#include "CivetServer.h"
#include "base/v1/msg.pb.h"
#include "civetweb.h"
#include "msg_q.h"
#include "util/log.h"

using namespace std::chrono_literals;

class WebSocketBase : public CivetWebSocketHandler
{
 public:
   explicit WebSocketBase(std::string name) : name_(std::move(name))
   {
   }

   bool handleConnection(CivetServer *server, const mg_connection *conn) override
   {
      (void)server, (void)conn;

      return true;
   }

   void handleReadyState(CivetServer *server, mg_connection *conn) override
   {
      (void)server, (void)conn;

      std::unique_lock<std::mutex> lock(mutex_);
      pool_.emplace(conn, std::make_shared<std::mutex>());
   }

   bool handleData(CivetServer *server, mg_connection *conn, int bits, char *data, size_t data_len) override
   {
      (void)server, (void)conn;

      if ((bits & 0x0F) == MG_WEBSOCKET_OPCODE_CONNECTION_CLOSE)
      {
         return false;
      }

      // Handle binary message - accumulate fragments until final fragment
      bool is_final_fragment = bits & 0x80;
      if (is_final_fragment)
      {
         // Process accumulated binary data
         std::string binary_data(data, data_len);

         // Try to parse as BaseMessage
         base::v1::BaseMessage message;
         if (message.ParseFromArray(data, data_len))
         {
            LOG("RECEIVED BINARY MESSAGE: {}", message.GetTypeName());

            // Route to message router
            msgq_->push_message(message);
         }
         else
         {
            LOG("DROPPED INVALID BINARY MESSAGE");
         }
      }
      return true;
   }

   void handleClose(CivetServer *server, const mg_connection *conn) override
   {
      (void)server;

      auto *connection = const_cast<mg_connection *>(conn);
      std::shared_ptr<std::mutex> user_lock;
      {
         std::unique_lock<std::mutex> lock(mutex_);
         user_lock = pool_[connection];
      }
      {
         std::unique_lock<std::mutex> lock_connection(*user_lock);
         std::unique_lock<std::mutex> lock(mutex_);
         pool_.erase(connection);
      }
   }

   bool sendData(mg_connection *conn, const std::string &data, bool skippable = false,
                 int op_code = MG_WEBSOCKET_OPCODE_TEXT)
   {
      std::shared_ptr<std::mutex> connection_lock;
      {
         std::unique_lock<std::mutex> lock(mutex_);
         connection_lock = pool_[conn];
      }

      if (!connection_lock->try_lock())
      {
         if (skippable)
         {
            return false;
         }
         connection_lock->lock();
         std::unique_lock<std::mutex> lock(mutex_);
      }

      int ret = mg_websocket_write(conn, op_code, data.c_str(), data.size());
      connection_lock->unlock();

      if (ret != static_cast<int>(data.size()))
      {
         if (data.empty() && ret == 2)
         {
            return true;
         }
         return false;
      }

      return true;
   }

   // Set the message router instance
   void setMessageRouter(std::shared_ptr<msg_q_t> router)
   {
      msgq_ = router;
   }

 private:
   const std::string name_;
   mutable std::mutex mutex_;
   std::unordered_map<mg_connection *, std::shared_ptr<std::mutex>> pool_;
   std::shared_ptr<msg_q_t> msgq_;
};

// ----------------------

void start_ws()
{
   constexpr uint32_t PORT = 8081;
   LOG("Hello, civetweb websocket port:{}!", PORT);

   mg_init_library(0);

   // clang-format off
   std::vector<std::string> options = {
      "listening_ports",               std::format("{}", PORT),
      "enable_websocket_ping_pong","yes",
      
      // cors
      "access_control_allow_headers",  "*",
      "access_control_allow_methods",  "*",
      "access_control_allow_origin",   "*",
   };
   // clang-format on

   auto server = std::make_shared<CivetServer>(options);
   auto ws = std::make_shared<WebSocketBase>("simple");

   // Create and set up message router
   auto msgq = std::make_shared<msg_q_t>();
   ws->setMessageRouter(msgq);

   server->addWebSocketHandler("/ws", *ws);
   while (true)
   {
      std::this_thread::sleep_for(1s);
   }
   server->close();
}
