#pragma once

namespace glory {

enum class LogLevel {
    Info,
    Warn,
    Error,
};

void log_info(const char* format, ...);
void log_warn(const char* format, ...);
void log_error(const char* format, ...);

} // namespace glory
