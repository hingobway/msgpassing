#pragma once

#include <memory>
#include <thread>
#include <atomic>

#include "msg_q.h"

class message_handler_t {
public:
    explicit message_handler_t(std::shared_ptr<msg_q_t> router);
    ~message_handler_t();

    // Start the message processing loop
    void start();
    
    // Stop the message processing loop
    void stop();

private:
    std::shared_ptr<msg_q_t> msgq_;
    std::atomic<bool> running_;
    std::thread processing_thread_;
    
    // Process messages from the router
    void processMessages();
};