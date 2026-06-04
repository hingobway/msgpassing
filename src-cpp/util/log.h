#pragma once

#include <format>
#include <iostream>

#define LOG(msg, ...) std::cout << std::format(msg "\n" __VA_OPT__(, ) __VA_ARGS__)
#define LOGC(msg, ...) std::cout << std::format(msg __VA_OPT__(, ) __VA_ARGS__)
