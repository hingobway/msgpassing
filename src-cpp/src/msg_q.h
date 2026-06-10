#pragma once

#include <mutex>
#include <queue>

#include "base/v1/msg.pb.h"

class msg_q_t
{
 public:
   // Thread-safe method to add a BaseMessage to the queue
   void push_message(const base::v1::BaseMessage &message);

   // Thread-safe method to get next message from queue (returns false if empty)
   bool pop_message(base::v1::BaseMessage &message);

 private:
   mutable std::mutex queue_mutex_;
   std::queue<base::v1::BaseMessage> message_queue_;
};
