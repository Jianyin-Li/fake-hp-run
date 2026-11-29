#include "ui.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "format.hpp"

UiState::UiState(Config cfg, std::string config_note)
    : cfg_(std::move(cfg)),
      rng_(std::random_device{}()),
      tprog_(cfg_.workers, 0.f),
      titer_(cfg_.workers, 0),
      tstate_(cfg_.workers, 0),
      cpu_((cfg_.cpu_min + cfg_.cpu_max) / 2.0),
      temp_((cfg_.temp_min + cfg_.temp_max) / 2.0),
      done_gib_(cfg_.download_gib * cfg_.download_start / 100.0),
      t_start_(std::time(nullptr)) {
    last_update = std::chrono::steady_clock::now();

    // 历史样本按最宽终端预留，渲染时只取最后 bars 个
    for (int i = 0; i < 512; ++i)
        cpu_hist_.push_back((float)rndf(cfg_.cpu_min, cfg_.cpu_max));

    push_log("[" + now_str() + "] " + config_note);
    push_log(fmt("[%s] job %d dispatched to %d workers",
                 now_str().c_str(), cfg_.job_id, cfg_.workers));
}

double UiState::rndf(double lo, double hi) {
    return std::uniform_real_distribution<double>(lo, hi)(rng_);
}

int UiState::rnd(int lo, int hi) {
    return std::uniform_int_distribution<int>(lo, hi)(rng_);
}

void UiState::push_log(std::string line) {
    logs_.push_back(std::move(line));
    while ((int)logs_.size() > cfg_.max_log_lines) logs_.pop_front();
}

void UiState::tick(double dt) {
    dt = std::min(dt, 5.0);
    ++tick_count_;

    // CPU 占用：范围宽、抖动大
    double cpu_target = rndf(cfg_.cpu_min, cfg_.cpu_max);
    cpu_ += (cpu_target - cpu_) * cfg_.cpu_smoothing + rndf(-cfg_.cpu_jitter, cfg_.cpu_jitter);
    cpu_ = std::clamp(cpu_, cfg_.cpu_min, cfg_.cpu_max);

    // 温度跟随负载，但用很小的 smoothing，变化平缓
    double load = (cfg_.cpu_max > cfg_.cpu_min)
                ? (cpu_ - cfg_.cpu_min) / (cfg_.cpu_max - cfg_.cpu_min)
                : 0.5;
    double temp_target = cfg_.temp_min + load * (cfg_.temp_max - cfg_.temp_min);
    temp_ += (temp_target - temp_) * cfg_.temp_smoothing
           + rndf(-cfg_.temp_jitter, cfg_.temp_jitter);
    temp_ = std::clamp(temp_, cfg_.temp_min, cfg_.temp_max);

    cpu_hist_.push_back((float)cpu_);
    if (cpu_hist_.size() > 512) cpu_hist_.pop_front();

    for (int i = 0; i < cfg_.workers; ++i) {
        if (rndf(0.0, 100.0) < cfg_.state_change) {
            double roll = rndf(0.0, 100.0);
            if (roll < cfg_.state_idle)                       tstate_[i] = 1;
            else if (roll < cfg_.state_idle + cfg_.state_sync) tstate_[i] = 2;
            else                                              tstate_[i] = 0;
        }
        tprog_[i] += (float)rndf(cfg_.progress_min, cfg_.progress_max);
        if (tprog_[i] >= 1.f) {
            tprog_[i] = 0.f;
            ++titer_[i]; ++total_iter_;
            if (rndf(0.0, 100.0) < cfg_.iter_log_percent) {
                push_log(fmt("[%s] W%02d iter=%d fft(n=4096) done",
                             now_str().c_str(), i, titer_[i]));
            }
        }
    }

    done_gib_ += rndf(cfg_.download_min, cfg_.download_max) * dt / 1024.0;  // MiB -> GiB
    if (done_gib_ > cfg_.download_gib) done_gib_ = cfg_.download_gib;

    if (tick_count_ % cfg_.msg_every_ticks == 0) {
        static const char* msgs[] = {
            "checkpoint saved (sparse)", "MPI barrier reached",
            "reducing partial sums",     "cache flush / prefetch",
            "gradient norm = 1.0e-9",    "allreduce ring: ok",
        };
        push_log("[" + now_str() + "] " + msgs[rnd(0, 5)]);
    }
}

ftxui::Element UiState::render(int width, int height) const {
    // ---------------- 根据终端尺寸分配空间 ----------------
    const int W = std::max(20, width);
    const int H = std::max(12, height);
    const int inner_w = W - 2;   // 去掉外边框
    const int inner_h = H - 2;

    const int cols      = std::clamp(inner_w / 14, 4, 8);
    const int grid_rows = (cfg_.workers + cols - 1) / cols;
    const int fixed_h   = 9 + grid_rows;   // 标题/分隔线/进度/worker 网格
    const int spare     = std::max(6, inner_h - fixed_h);
    const int chart_h   = std::clamp((int)std::lround(spare * cfg_.chart_percent / 100.0), 4, 40);
    const int log_h     = std::max(2, spare - chart_h);

    // ---------------- 构建界面 ----------------
    ftxui::Element header = ftxui::hbox({
        ftxui::text(fmt(" HPC Job #%d ", cfg_.job_id)) | ftxui::bold | ftxui::bgcolor(ftxui::Color::Blue),
        ftxui::text(" RUNNING ") | ftxui::bold | ftxui::color(ftxui::Color::Green),
        ftxui::filler(),
        ftxui::text(" uptime " + fmt_uptime(t_start_) + " ") | ftxui::color(ftxui::Color::GrayLight),
        ftxui::text(" [q] quit ") | ftxui::dim,
    });

    const double load = (cfg_.cpu_max > cfg_.cpu_min)
                      ? (cpu_ - cfg_.cpu_min) / (cfg_.cpu_max - cfg_.cpu_min)
                      : 0.5;
    const double temp_frac = (cfg_.temp_max > cfg_.temp_min)
                           ? (temp_ - cfg_.temp_min) / (cfg_.temp_max - cfg_.temp_min)
                           : 0.5;
    const double power  = cfg_.power_min  + load * (cfg_.power_max  - cfg_.power_min);
    const double gflops = cfg_.gflops_min + load * (cfg_.gflops_max - cfg_.gflops_min);

    ftxui::Element cpuline = ftxui::hbox({
        ftxui::text(" CPU ") | ftxui::bold,
        ftxui::text(fmt("%3.0f%% ", cpu_)) | ftxui::bold | ftxui::color(level_color(load)),
        ftxui::separator(),
        ftxui::text(fmt(" TEMP %.1fC ", temp_)) | ftxui::color(level_color(temp_frac)),
        ftxui::text(fmt(" PWR %dW ", (int)std::lround(power))) | ftxui::color(ftxui::Color::Yellow),
        ftxui::text(fmt(" GFLOPS %.2e ", gflops)) | ftxui::color(ftxui::Color::Magenta),
        ftxui::text(fmt(" ITER %lld ", total_iter_)) | ftxui::color(ftxui::Color::Cyan),
        ftxui::filler(),
    });

    // 图表横向铺满：每列 1 格宽，高度随终端伸缩
    const int bars  = std::min(std::max(inner_w - 2, 8), (int)cpu_hist_.size());
    const int cells = std::max(1, chart_h - 2);   // 去掉图表边框
    ftxui::Elements cols_el;
    for (std::size_t i = cpu_hist_.size() - bars; i < cpu_hist_.size(); ++i) {
        int h = std::clamp((int)std::lround(cpu_hist_[i] / 100.0 * cells), 0, cells);
        ftxui::Elements col;
        for (int r = 0; r < cells; ++r) {
            bool on = (cells - r) <= h;
            double frac = cells > 1 ? (double)r / (cells - 1) : 0.0;  // 0=顶
            ftxui::Color c = frac < 0.25 ? ftxui::Color::Red
                           : (frac < 0.55 ? ftxui::Color::Yellow : ftxui::Color::Green);
            col.push_back(ftxui::text(" ") | ftxui::bgcolor(on ? c : ftxui::Color::Black));
        }
        cols_el.push_back(ftxui::vbox(col));
    }
    ftxui::Element chart = ftxui::hbox(cols_el) | ftxui::border;

    ftxui::Elements grid;
    for (int r = 0; r < grid_rows; ++r) {
        ftxui::Elements row;
        for (int c = 0; c < cols; ++c) {
            int i = r * cols + c;
            if (i >= cfg_.workers) break;
            ftxui::Color col = ftxui::Color::Green;
            const char* st = "RUN";
            if (tstate_[i] == 1) { col = ftxui::Color::Yellow; st = "IDL"; }
            else if (tstate_[i] == 2) { col = ftxui::Color::Cyan; st = "SYN"; }
            row.push_back(ftxui::hbox({
                ftxui::text(fmt("W%02d", i)) | ftxui::color(ftxui::Color::GrayLight),
                ftxui::text(" "),
                ftxui::text(st) | ftxui::color(col) | ftxui::bold,
                ftxui::text(" "),
                ftxui::text(fmt("%3d%%", (int)(tprog_[i] * 100))) | ftxui::color(col),
            }) | ftxui::flex);
        }
        grid.push_back(ftxui::hbox(row));
    }

    const double frac = cfg_.download_gib > 0 ? done_gib_ / cfg_.download_gib : 0.0;
    ftxui::Element prog = ftxui::hbox({
        ftxui::text(" Progress ") | ftxui::bold,
        ftxui::gauge((float)frac) | ftxui::flex | ftxui::color(ftxui::Color::Blue),
        ftxui::text(fmt(" %.2f GiB / %.2f GiB  %5.2f%% ",
                        done_gib_, cfg_.download_gib, frac * 100.0))
            | ftxui::color(ftxui::Color::GrayLight),
    });

    ftxui::Elements log_lines;
    int n = 0;
    for (auto it = logs_.rbegin(); it != logs_.rend() && n < log_h; ++it, ++n) {
        std::string line = *it;
        if ((int)line.size() > inner_w - 1) line.resize(inner_w - 1);
        log_lines.push_back(ftxui::text(line) | ftxui::color(ftxui::Color::GrayLight));
    }
    std::reverse(log_lines.begin(), log_lines.end());
    ftxui::Element logbox = ftxui::vbox(log_lines) | ftxui::flex;

    return ftxui::vbox({
        header, ftxui::separator(),
        cpuline, chart,
        ftxui::separator(),
        ftxui::text(fmt(" WORKERS (%d) ", cfg_.workers)) | ftxui::bold,
        ftxui::vbox(grid),
        ftxui::separator(),
        prog,
        ftxui::separator(),
        ftxui::text(" LOG ") | ftxui::bold,
        logbox,
    }) | ftxui::border | ftxui::flex;
}
