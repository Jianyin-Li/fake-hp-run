#include <atomic>
#include <chrono>
#include <thread>

#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>

#include "config.hpp"
#include "ui.hpp"

int main() {
    Config cfg;
    const std::string cfg_note = load_config(config_path(), cfg);

    auto screen = ftxui::ScreenInteractive::Fullscreen();
    UiState state(cfg, cfg_note);

    auto renderer = ftxui::Renderer([&] {
        auto now = std::chrono::steady_clock::now();
        double dt = std::chrono::duration<double>(now - state.last_update).count();
        if (dt >= state.tick_seconds() * 0.9) {
            state.last_update = now;
            state.tick(dt);
        }
        return state.render(screen.dimx(), screen.dimy());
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
            std::this_thread::sleep_for(std::chrono::milliseconds(state.config().tick_ms));
            if (!running.load()) break;
            screen.PostEvent(ftxui::Event::Custom);
        }
    });

    screen.Loop(component);
    running = false;
    ticker.join();
    return 0;
}
