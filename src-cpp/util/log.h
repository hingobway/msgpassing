#pragma once

#include <format>
#include <iostream>

// not LOG: absl (pulled in by protobuf headers) and glog both define LOG
#define LOGF(msg, ...) std::cout << std::format(msg __VA_OPT__(, ) __VA_ARGS__) << std::endl
#define LOGCF(msg, ...) std::cout << std::format(msg __VA_OPT__(, ) __VA_ARGS__)
