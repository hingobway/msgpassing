#pragma once

#include <thread>

// registers the demo handlers and the inbound log tap, then starts the periodic
// tick; stopping or dropping the returned thread ends the tick
std::jthread start_demo();
