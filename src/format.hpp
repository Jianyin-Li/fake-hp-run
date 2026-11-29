#pragma once

#include <cstdio>
#include <ctime>
#include <string>

#include <ftxui/dom/elements.hpp>

// 简单的 printf 风格字符串格式化
template <typename... Args>
std::string fmt(const char* f, Args... args) {
    char buf[256];
    std::snprintf(buf, sizeof buf, f, args...);
    return buf;
}

std::string now_str();
std::string fmt_uptime(std::time_t start);

// 0..1 的负载比例 -> 绿/黄/红
ftxui::Color level_color(double frac);
