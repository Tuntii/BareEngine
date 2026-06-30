#pragma once

namespace bare::core::log {

void info(const char* message);
void error(const char* message);

} // namespace bare::core::log

#define BARE_LOG_INFO(msg)  bare::core::log::info(msg)
#define BARE_LOG_ERROR(msg) bare::core::log::error(msg)