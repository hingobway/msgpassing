#include "msg_q.h"
#include <mutex>

void msg_q_t::push_message(const base::v1::BaseMessage &message)
{
   std::lock_guard<std::mutex> lock(queue_mutex_);
   message_queue_.push(message);
}

bool msg_q_t::pop_message(base::v1::BaseMessage &message)
{
   std::lock_guard<std::mutex> lock(queue_mutex_);
   if (message_queue_.empty())
   {
      return false;
   }
   message = message_queue_.front();
   message_queue_.pop();
   return true;
}
