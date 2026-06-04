
#include "protos/base/v1/user.pb.h"

#include <cstddef>
#include <cstdint>
#include <format>
#include <iostream>
#include <vector>

#define LOG(msg, ...)                                                          \
  std::cout << std::format(msg "\n" __VA_OPT__(, ) __VA_ARGS__)
#define LOGC(msg, ...) std::cout << std::format(msg __VA_OPT__(, ) __VA_ARGS__)

int main() {
  using base::v1::User;

  User user;
  // user.set_age(39);
  user.set_name("michael b foster");
  user.set_role(User::ROLE_CONTRIBUTOR);

  for (size_t i = 0; i < 1; i++) {
    auto &note = *user.add_notes();
    note.set_body(std::format("this is note number {}", i + 1));
  }

  std::vector<uint8_t> msg(user.ByteSizeLong());
  (void)user.SerializeToArray(msg.data(), msg.size());

  LOG("THE MESSAGE:");
  for (const auto &b : msg) {
    LOGC("{:02X}", b);
  }
  LOG("\n");

  return 0;
}
