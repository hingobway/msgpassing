#include "msg_handler.h"
#include "util/log.h"

using namespace std::chrono_literals;

message_handler_t::message_handler_t(std::shared_ptr<msg_q_t> router) : msgq_(router), running_(false)
{
}

message_handler_t::~message_handler_t()
{
   stop();
}

void message_handler_t::start()
{
   if (running_.exchange(true))
   {
      return; // Already running
   }

   processing_thread_ = std::thread(&message_handler_t::processMessages, this);
}

void message_handler_t::stop()
{
   if (!running_.exchange(false))
   {
      return; // Not running
   }

   if (processing_thread_.joinable())
   {
      processing_thread_.join();
   }
}

void message_handler_t::processMessages()
{
   base::v1::BaseMessage message;

   while (running_)
   {
      // Try to get next message from router
      if (msgq_->pop_message(message))
      {
         LOG("Processing message type: {}", message.GetTypeName());

         // Handle different message types based on the oneof field
         switch (message.msg_case())
         {
         case base::v1::BaseMessage::kType1: {
            const auto &type1 = message.type1();
            LOG("  Type1 - Hello: {}", type1.hello());
            break;
         }
         case base::v1::BaseMessage::kType2: {
            const auto &type2 = message.type2();
            LOG("  Type2 - Status: {}, Hello: {}", type2.status(), type2.hello());
            break;
         }
         default:
            LOG("  Unknown message type");
            break;
         }
      }
      else
      {
         // No messages available, sleep briefly to avoid busy waiting
         std::this_thread::sleep_for(10ms);
      }
   }

   LOG("Message processing loop stopped");
}
