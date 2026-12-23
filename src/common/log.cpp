#include "log.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <share.h>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace gtmf::log {

namespace {
std::mutex  g_log_mtx;
FILE*       g_log_file = nullptr;
LoaderLogFn g_loader_sink = nullptr;
} // namespace

void init(const char* log_path_utf8, LoaderLogFn loader_sink) {
    std::lock_guard<std::mutex> lk(g_log_mtx);
    g_loader_sink = loader_sink;
    if (g_log_file) {
        fclose(g_log_file);
        g_log_file = nullptr;
    }
    if (log_path_utf8 && log_path_utf8[0]) {
        g_log_file = _fsopen(log_path_utf8, "w", _SH_DENYNO);
        if (g_log_file) {
            setvbuf(g_log_file, nullptr, _IONBF, 0);
        }
    }
}

void shutdown() {
    std::lock_guard<std::mutex> lk(g_log_mtx);
    if (g_log_file) {
        fclose(g_log_file);
        g_log_file = nullptr;
    }
    g_loader_sink = nullptr;
}

void write(const char* level, const char* fmt, ...) {
    char msg[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    msg[sizeof(msg) - 1] = '\0';

    SYSTEMTIME st{};
    GetLocalTime(&st);

    std::lock_guard<std::mutex> lk(g_log_mtx);
    if (g_log_file) {
        fprintf(g_log_file, "[%02u:%02u:%02u.%03u] [%s] %s\n",
                st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
                level ? level : "INFO", msg);
    }
    if (g_loader_sink) {
        g_loader_sink("gtmf_tactical_qol", msg);
    }
}

} // namespace gtmf::log
