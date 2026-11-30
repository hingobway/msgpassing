
#include "protos/base/v1/msg.pb.h"
#include "protos/base/v1/user.pb.h"

#include <cstddef>
#include <cstdint>
#include <vector>

#include "util/log.h"

#include "ws.h"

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

      LOGF("THE MESSAGE:");
      for (const auto &b : bin)
      {
         LOGCF("{:02X}", b);
      }
      LOGF("\n");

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

   LOGF("THE MESSAGE:");
   for (const auto &b : msg)
   {
      LOGCF("{:02X}", b);
   }
   LOGF("\n");

   start_ws();

   LOGF("exiting now...");

   return 0;
}
