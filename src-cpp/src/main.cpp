
#include "base/v1/msg.pb.h"
#include "protos/base/v1/user.pb.h"

#include <cstddef>
#include <cstdint>
#include <thread>
#include <vector>

#include "util/log.h"

#include "ws.h"
#include "msg_q.h"
#include "msg_handler.h"

int main()
{
   using base::v1::User, base::v1::BaseMessage;

   {
      BaseMessage bmsg;
      auto &msg = *bmsg.mutable_type2();
      msg.set_hello("my message to you");
      msg.set_status(true);

      std::vector<uint8_t> bin(bmsg.ByteSizeLong());
      (void)bmsg.SerializeToArray(bin.data(), bin.size());

      LOG("{}:", msg.GetTypeName());
      for (const auto &b : bin)
      {
         LOGC("{:02X}", b);
      }
      LOG("\n");

      // switch (bmsg.msg_case())
      // {
      // case BaseMessage::kType1: {
      //    const auto &msg = bmsg.type1();
      // }
      // break;
      // case BaseMessage::kType2: {
      // }
      // break;
      // default: {
      // }
      // break;
      // }
      // return 0;
   }

   User user;
   // user.set_age(39);
   user.set_name("michael b foster");
   user.set_role(User::ROLE_CONTRIBUTOR);
   for (size_t i = 0; i < 2; i++)
   {
      auto &note = *user.add_notes();
      note.set_body(std::format("note #{}", i + 1));
   }

   std::vector<uint8_t> msg(user.ByteSizeLong());
   (void)user.SerializeToArray(msg.data(), msg.size());

   LOG("{}:", user.GetTypeName());
   for (const auto &b : msg)
   {
      LOGC("{:02X}", b);
   }
   LOG("\n");

   LOG("# of threads possible is {}", std::thread::hardware_concurrency());

   // Create message router and handler
   auto msgq = std::make_shared<msg_q_t>();
   auto message_handler = std::make_shared<message_handler_t>(msgq);
   
   // Start the message handler
   message_handler->start();
   
   // Start WebSocket server
   std::thread ws_thread(start_ws);
   
   // Set the message router in WebSocket handler (this is done in start_ws now)
   
   LOG("exiting now...");

   if (ws_thread.joinable())
   {
      LOG("ws joined!");
      ws_thread.join();
   }
   else
   {
      LOG("couldnt join ws.");
   }

   // Stop the message handler
   message_handler->stop();

   return 0;
}
