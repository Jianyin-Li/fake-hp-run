#pragma once

#include <chrono>
#include <ctime>
#include <deque>
#include <random>
#include <string>
#include <vector>

#include <ftxui/dom/elements.hpp>

#include "config.hpp"

// 模拟状态 + 界面渲染。
// main.cpp 只负责事件循环，所有随时间变化的数据和布局都在这里。
class UiState {
public:
    UiState(Config cfg, std::string config_note);

    // 推进一个 tick（dt 为秒）
    void tick(double dt);

    // 按终端尺寸生成整屏元素
    ftxui::Element render(int width, int height) const;

    const Config& config() const { return cfg_; }
    double tick_seconds() const { return cfg_.tick_ms / 1000.0; }

    std::chrono::steady_clock::time_point last_update;

private:
    double rndf(double lo, double hi);
    int rnd(int lo, int hi);
    void push_log(std::string line);

    Config cfg_;
    std::mt19937 rng_;

    std::vector<float> tprog_;
    std::vector<int>   titer_;
    std::vector<int>   tstate_;   // 0=RUN 1=IDL 2=SYN

    double cpu_;
    double temp_;
    std::deque<float> cpu_hist_;

    std::deque<std::string> logs_;
    double done_gib_;
    std::time_t t_start_;
    long long total_iter_ = 0;
    long long tick_count_ = 0;
};
