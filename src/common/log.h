#pragma once
#include <cstdarg>

namespace gtmf::log {

using LoaderLogFn = void(__cdecl*)(const char* plugin_name, const char* message);

void init(const char* log_path_utf8, LoaderLogFn loader_sink = nullptr);
void shutdown();

void write(const char* level, const char* fmt, ...);

} // namespace gtmf::log

#define LOG_INFO(fmt, ...)  ::gtmf::log::write("INFO",  fmt, ##__VA_ARGS__)
#define LOG_WARN(fmt, ...)  ::gtmf::log::write("WARN",  fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) ::gtmf::log::write("ERROR", fmt, ##__VA_ARGS__)
