
#include "protos/base/v1/user.pb.h"

#include <format>
#include <iostream>
int main() {
  using base::v1::User;

  User user;
  user.set_age(3);
  user.set_name("michael b foster");
  user.set_role(User::ROLE_OWNER);

  std::string role_name = User::Role_Name(user.role()).data();

  std::cout << std::format("hi there user {}! You are a {}.", user.name(),
                           role_name)
            << std::endl;

  return 0;

  //
}
