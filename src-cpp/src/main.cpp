
#include "protos/base/v1/user.pb.h"

#include <cstddef>
#include <cstdint>
#include <vector>

#include "util/log.h"

#include "ws.h"

int main()
{
   using base::v1::User;

   if (false) return 1;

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

   LOG("THE MESSAGE:");
   for (const auto &b : msg)
   {
      LOGC("{:02X}", b);
   }
   LOG("\n");

   start_ws();

   LOG("exiting now...");

   return 0;
}
