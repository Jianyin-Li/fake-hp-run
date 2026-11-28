#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <deque>
#include <random>
#include <string>
#include <thread>
#include <vector>

static std::string now_str() {
    auto t  = std::chrono::system_clock::now();
    std::time_t tt = std::chrono::system_clock::to_time_t(t);
    std::tm tm; localtime_r(&tt, &tm);
    char buf[32];
    std::strftime(buf, sizeof buf, "%y-%m-%d %T", &tm);
    return buf;
}

static std::string fmt_uptime(std::time_t start) {
    long long s = (long long)(std::time(nullptr) - start);
    char buf[32];
    std::snprintf(buf, sizeof buf, "%02lld:%02lld:%02lld",
                  s / 3600, (s % 3600) / 60, s % 60);
    return buf;
}

int main() {
    auto screen = ftxui::ScreenInteractive::Fullscreen();

    std::mt19937 rng(std::random_device{}());
    auto rnd  = [&](int lo, int hi){ return std::uniform_int_distribution<int>(lo, hi)(rng); };
    auto rndf = [&](double lo, double hi){ return std::uniform_real_distribution<double>(lo, hi)(rng); };

    constexpr int NTHREADS = 32;
    std::vector<float> tprog (NTHREADS, 0.f);
    std::vector<int>   titer (NTHREADS, 0);
    std::vector<int>   tstate(NTHREADS, 0);   // 0=RUN 1=IDL 2=SYN

    std::deque<float> cpu_hist(64, 96.f);
    std::deque<std::string> logs;
    logs.push_back("[" + now_str() + "] job 1337 dispatched to 32 workers");

    double done_units = 1946.0;
    const double total_units = 33382.0;
    std::time_t t_start = std::time(nullptr);
    long long total_iter = 0, tick = 0;

    auto last_update = std::chrono::steady_clock::now();

    auto renderer = ftxui::Renderer([&] {
        auto now = std::chrono::steady_clock::now();
        double dt = std::chrono::duration<double>(now - last_update).count();
        if (dt >= 0.1) {
            last_update = now;
            ++tick;

            float target = (float)rndf(93, 100);
            float last   = cpu_hist.back();
            float next   = last + (target - last) * 0.4f + (float)rndf(-0.6, 0.6);
            next = std::clamp(next, 88.f, 100.f);
            cpu_hist.push_back(next);
            if (cpu_hist.size() > 64) cpu_hist.pop_front();

            for (int i = 0; i < NTHREADS; ++i) {
                if (rnd(0, 50) == 0) tstate[i] = rnd(0, 2);
                tprog[i] += (float)rndf(0.008, 0.05);
                if (tprog[i] >= 1.f) {
                    tprog[i] = 0.f;
                    ++titer[i]; ++total_iter;
                    if (rnd(0, 4) == 0) {
                        char buf[128];
                        std::snprintf(buf, sizeof buf,
                            "[%s] W%02d iter=%d fft(n=4096) done",
                            now_str().c_str(), i, titer[i]);
                        logs.push_back(buf);
                        if (logs.size() > 300) logs.pop_front();
                    }
                }
            }

            done_units += rndf(0.02, 0.35);
            if (done_units > total_units) done_units = total_units;

            if (tick % 13 == 0) {
                static const char* msgs[] = {
                    "checkpoint saved (sparse)", "MPI barrier reached",
                    "reducing partial sums",     "cache flush / prefetch",
                    "gradient norm = 1.0e-9",    "allreduce ring: ok",
                };
                logs.push_back("[" + now_str() + "] " + msgs[rnd(0, 5)]);
                if (logs.size() > 300) logs.pop_front();
            }
        }

        // ---------------- 构建界面 ----------------
        ftxui::Element header = ftxui::hbox({
            ftxui::text(" HPC Job #1337 ") | ftxui::bold | ftxui::bgcolor(ftxui::Color::Blue),
            ftxui::text(" RUNNING ") | ftxui::bold | ftxui::color(ftxui::Color::Green),
            ftxui::filler(),
            ftxui::text(" uptime " + fmt_uptime(t_start) + " ") | ftxui::color(ftxui::Color::GrayLight),
            ftxui::text(" [q] quit ") | ftxui::dim,
        });

        const int CH = 8;
        ftxui::Elements cols;
        for (float v : cpu_hist) {
            int h = std::clamp((int)std::lround(v / 100.0 * CH), 0, CH);
            ftxui::Elements col;
            for (int r = 0; r < CH; ++r) {
                bool on = (CH - r) <= h;
                ftxui::Color c = (r < 2) ? ftxui::Color::Red
                               : (r < 4 ? ftxui::Color::Yellow : ftxui::Color::Green);
                col.push_back(ftxui::text(" ") | ftxui::bgcolor(on ? c : ftxui::Color::Black));
            }
            cols.push_back(ftxui::vbox(col));
        }
        ftxui::Element chart = ftxui::hbox(cols) | ftxui::border;

        ftxui::Element cpuline = ftxui::hbox({
            ftxui::text(" CPU ") | ftxui::bold,
            ftxui::text(std::to_string((int)cpu_hist.back()) + "% ") | ftxui::bold | ftxui::color(ftxui::Color::Green),
            ftxui::separator(),
            ftxui::text(" GFLOPS 1.2e15 ") | ftxui::color(ftxui::Color::Magenta),
            ftxui::text(" TEMP 82C ")     | ftxui::color(ftxui::Color::Red),
            ftxui::text(" PWR 480W ")     | ftxui::color(ftxui::Color::Yellow),
            ftxui::text(" ITER " + std::to_string(total_iter) + " ") | ftxui::color(ftxui::Color::Cyan),
            ftxui::filler(),
        });

        const int COLS = 8;
        ftxui::Elements grid;
        for (int r = 0; r < (NTHREADS + COLS - 1) / COLS; ++r) {
            ftxui::Elements row;
            for (int c = 0; c < COLS; ++c) {
                int i = r * COLS + c;
                if (i >= NTHREADS) break;
                ftxui::Color col = ftxui::Color::Green;
                const char* st = "RUN";
                if (tstate[i] == 1) { col = ftxui::Color::Yellow; st = "IDL"; }
                else if (tstate[i] == 2) { col = ftxui::Color::Cyan; st = "SYN"; }
                char name[16], pct[8];
                std::snprintf(name, sizeof name, "W%02d", i);
                std::snprintf(pct,  sizeof pct,  "%3d%%", (int)(tprog[i] * 100));
                row.push_back(ftxui::hbox({
                    ftxui::text(name) | ftxui::color(ftxui::Color::GrayLight),
                    ftxui::text(" "),
                    ftxui::text(st) | ftxui::color(col) | ftxui::bold,
                    ftxui::text(" "),
                    ftxui::text(pct) | ftxui::color(col),
                }) | ftxui::flex);
            }
            grid.push_back(ftxui::hbox(row));
        }

        float frac = (float)(done_units / total_units);
        char pbuf[64];
        std::snprintf(pbuf, sizeof pbuf, " %.2f GiB / 32.60 GiB  %5.2f%% ",
                      done_units / 1024.0, frac * 100.0);
        ftxui::Element prog = ftxui::hbox({
            ftxui::text(" Progress ") | ftxui::bold,
            ftxui::gauge(frac) | ftxui::flex | ftxui::color(ftxui::Color::Blue),
            ftxui::text(pbuf) | ftxui::color(ftxui::Color::GrayLight),
        });

        ftxui::Elements log_lines;
        int n = 0;
        for (auto it = logs.rbegin(); it != logs.rend() && n < 8; ++it, ++n)
            log_lines.push_back(ftxui::text(*it) | ftxui::color(ftxui::Color::GrayLight));
        std::reverse(log_lines.begin(), log_lines.end());
        ftxui::Element logbox = ftxui::vbox({ ftxui::filler(), ftxui::vbox(log_lines) }) | ftxui::flex;

        return ftxui::vbox({
            header, ftxui::separator(),
            cpuline, chart,
            ftxui::separator(),
            ftxui::text(" WORKERS ") | ftxui::bold,
            ftxui::vbox(grid),
            ftxui::separator(),
            prog,
            ftxui::separator(),
            ftxui::text(" LOG ") | ftxui::bold,
            logbox,
        }) | ftxui::border | ftxui::flex;
    });

    auto component = ftxui::CatchEvent(renderer, [&](ftxui::Event e) {
        if (e == ftxui::Event::Character('q') || e == ftxui::Event::Escape) {
            screen.ExitLoopClosure()();
            return true;
        }
        return false;
    });

    std::atomic<bool> running{true};
    std::thread ticker([&] {
        while (running.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            if (!running.load()) break;
            screen.PostEvent(ftxui::Event::Custom);
        }
    });

    screen.Loop(component);
    running = false;
    ticker.join();
    return 0;
}
