#pragma once

#include <memory>
#include "msg_q.h"

void start_ws(std::shared_ptr<msg_q_t> msgq);
