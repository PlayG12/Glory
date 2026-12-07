#include "glory/engine/log.h"

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>

#include <io.h>
#include <windows.h>

namespace glory {
namespace {

const char* level_name(LogLevel level) {
    switch (level) {
    case LogLevel::Info:
        return "INFO";
    case LogLevel::Warn:
        return "WARN";
    case LogLevel::Error:
        return "ERROR";
    }
    return "INFO";
}

// 控制台默认代码页是 GBK，直接写 UTF-8 字节会乱码；
// 控制台场景转成 UTF-16 输出，重定向到文件/管道时仍保持 UTF-8。
void write_line(std::FILE* stream, const char* text) {
    const HANDLE handle = reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(stream)));
    DWORD mode = 0;
    if (handle != INVALID_HANDLE_VALUE && GetConsoleMode(handle, &mode) != 0) {
        const int wide_length = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
        if (wide_length > 1) {
            std::wstring wide(static_cast<size_t>(wide_length), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, text, -1, wide.data(), wide_length);
            wide.resize(static_cast<size_t>(wide_length - 1));

            DWORD written = 0;
            WriteConsoleW(handle, wide.c_str(), static_cast<DWORD>(wide.size()), &written, nullptr);
            return;
        }
    }

    std::fwrite(text, 1, std::strlen(text), stream);
    std::fflush(stream);
}

void write_log(LogLevel level, const char* format, std::va_list args) {
    const auto now = std::chrono::system_clock::now();
    const std::time_t seconds = std::chrono::system_clock::to_time_t(now);
    const auto milliseconds =
        std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;

    std::tm local_time{};
    localtime_s(&local_time, &seconds);

    char message[1024] = {};
    std::vsnprintf(message, sizeof(message), format, args);

    char line[1152] = {};
    std::snprintf(line, sizeof(line), "[%02d:%02d:%02d.%03d] [%s] %s\n", local_time.tm_hour,
                  local_time.tm_min, local_time.tm_sec, static_cast<int>(milliseconds.count()),
                  level_name(level), message);

    std::FILE* stream = level == LogLevel::Error ? stderr : stdout;
    write_line(stream, line);
}

} // namespace

void log_info(const char* format, ...) {
    std::va_list args;
    va_start(args, format);
    write_log(LogLevel::Info, format, args);
    va_end(args);
}

void log_warn(const char* format, ...) {
    std::va_list args;
    va_start(args, format);
    write_log(LogLevel::Warn, format, args);
    va_end(args);
}

void log_error(const char* format, ...) {
    std::va_list args;
    va_start(args, format);
    write_log(LogLevel::Error, format, args);
    va_end(args);
}

} // namespace glory
