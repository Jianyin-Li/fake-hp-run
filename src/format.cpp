#include "format.hpp"

#include <chrono>

std::string now_str() {
    auto t  = std::chrono::system_clock::now();
    std::time_t tt = std::chrono::system_clock::to_time_t(t);
    std::tm tm; localtime_r(&tt, &tm);
    char buf[32];
    std::strftime(buf, sizeof buf, "%y-%m-%d %T", &tm);
    return buf;
}

std::string fmt_uptime(std::time_t start) {
    long long s = (long long)(std::time(nullptr) - start);
    char buf[32];
    std::snprintf(buf, sizeof buf, "%02lld:%02lld:%02lld",
                  s / 3600, (s % 3600) / 60, s % 60);
    return buf;
}

ftxui::Color level_color(double frac) {
    if (frac < 0.55) return ftxui::Color::Green;
    if (frac < 0.80) return ftxui::Color::Yellow;
    return ftxui::Color::Red;
}
