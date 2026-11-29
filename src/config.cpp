#include "config.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>

namespace {

std::string trim(std::string s) {
    auto not_space = [](unsigned char c) { return !std::isspace(c); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), not_space));
    s.erase(std::find_if(s.rbegin(), s.rend(), not_space).base(), s.end());
    return s;
}

std::string strip_comment(const std::string& line) {
    bool in_single = false, in_double = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (c == '\'' && !in_double)      in_single = !in_single;
        else if (c == '"' && !in_single)  in_double = !in_double;
        else if (c == '#' && !in_single && !in_double) return line.substr(0, i);
    }
    return line;
}

std::string unquote(const std::string& v) {
    if (v.size() >= 2 &&
        ((v.front() == '"' && v.back() == '"') ||
         (v.front() == '\'' && v.back() == '\''))) {
        return v.substr(1, v.size() - 2);
    }
    return v;
}

// 够用的 TOML 子集：[section] / [a.b] / key = 数字|字符串 / # 注释
std::map<std::string, std::string> parse_toml(std::istream& in) {
    std::map<std::string, std::string> kv;
    std::string raw, section;
    while (std::getline(in, raw)) {
        std::string line = trim(strip_comment(raw));
        if (line.empty()) continue;
        if (line.front() == '[') {
            auto end = line.find(']');
            if (end == std::string::npos) continue;
            section = trim(line.substr(1, end - 1));
            continue;
        }
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = trim(line.substr(0, eq));
        std::string val = trim(line.substr(eq + 1));
        if (key.empty() || val.empty()) continue;
        kv[section.empty() ? key : section + "." + key] = val;
    }
    return kv;
}

double get_num(const std::map<std::string, std::string>& kv,
               const std::string& key, double fallback) {
    auto it = kv.find(key);
    if (it == kv.end()) return fallback;
    try {
        return std::stod(unquote(it->second));
    } catch (...) {
        return fallback;
    }
}

int get_int(const std::map<std::string, std::string>& kv,
            const std::string& key, int fallback) {
    return (int)std::lround(get_num(kv, key, fallback));
}

std::string pretty_path(const std::string& path) {
    const char* home = std::getenv("HOME");
    if (home && *home) {
        std::string h(home);
        if (path.rfind(h, 0) == 0) return "~" + path.substr(h.size());
    }
    return path;
}

const char* kDefaultToml = R"(# fake-hp-run 配置
# 修改后重新启动程序生效；缺失的项使用程序内默认值。
# 所有 min/max 都可以按需调整范围。

[job]
id = 1337
workers = 32
# 刷新间隔（毫秒）
tick_ms = 100

[download]
# 模拟下载文件总大小（GiB）
size_gib = 32.6
# 下载速度范围（MiB/s）
speed_min_mib_s = 16.0
speed_max_mib_s = 32.0
# 启动时已完成百分比
start_percent = 5.8

[cpu]
# CPU 占用百分比范围：默认范围宽、波动大
percent_min = 55.0
percent_max = 100.0
# 每 tick 向新目标靠拢的比例（0..1），越大波动越剧烈
smoothing = 0.65
# 每次叠加的随机抖动（百分点）
jitter = 6.0

[cpu.temperature]
# CPU 温度范围（摄氏度）：默认范围窄、变化平缓
min = 45.0
max = 85.0
# 每 tick 向目标温度靠拢的比例（0..1），越小越平缓
smoothing = 0.04
# 每次叠加的随机抖动（摄氏度）
jitter = 0.15

[power]
# 功耗范围（W），随 CPU 负载在区间内变化
min_w = 180.0
max_w = 500.0

[gflops]
# 算力范围（FLOPS），随 CPU 负载在区间内变化
min = 4.0e14
max = 1.2e15

[workers]
# 每个 worker 每 tick 的进度增量范围
progress_min = 0.008
progress_max = 0.050
# 每 tick 切换 RUN/IDL/SYN 状态的概率（%）
state_change_percent = 2.0
# 切换后进入 IDL / SYN 的概率（%），剩余为 RUN
idle_percent = 33.0
sync_percent = 33.0

[log]
# 每次迭代完成时记录日志的概率（%）
iter_log_percent = 20.0
# 定期消息间隔（tick）
message_every_ticks = 13
# 日志缓存行数
max_lines = 300

[ui]
# 图表占可伸缩区域的比例（%），其余给日志
chart_percent = 55.0
)";

void sanitize(Config& c) {
    c.workers = std::clamp(c.workers, 1, 256);
    c.tick_ms = std::clamp(c.tick_ms, 20, 2000);

    if (c.download_gib <= 0.0) c.download_gib = 32.6;
    if (c.download_max < c.download_min) std::swap(c.download_min, c.download_max);
    c.download_min   = std::max(0.0, c.download_min);
    c.download_max   = std::max(0.0, c.download_max);
    c.download_start = std::clamp(c.download_start, 0.0, 100.0);

    c.cpu_min = std::clamp(c.cpu_min, 0.0, 100.0);
    c.cpu_max = std::clamp(c.cpu_max, 0.0, 100.0);
    if (c.cpu_max < c.cpu_min) std::swap(c.cpu_min, c.cpu_max);
    c.cpu_smoothing = std::clamp(c.cpu_smoothing, 0.0, 1.0);
    c.cpu_jitter    = std::max(0.0, c.cpu_jitter);

    if (c.temp_max < c.temp_min) std::swap(c.temp_min, c.temp_max);
    c.temp_smoothing = std::clamp(c.temp_smoothing, 0.0, 1.0);
    c.temp_jitter    = std::max(0.0, c.temp_jitter);

    if (c.power_max < c.power_min) std::swap(c.power_min, c.power_max);
    c.power_min = std::max(0.0, c.power_min);
    c.power_max = std::max(0.0, c.power_max);

    if (c.gflops_max < c.gflops_min) std::swap(c.gflops_min, c.gflops_max);
    c.gflops_min = std::max(0.0, c.gflops_min);
    c.gflops_max = std::max(0.0, c.gflops_max);

    if (c.progress_max < c.progress_min) std::swap(c.progress_min, c.progress_max);
    c.progress_min = std::clamp(c.progress_min, 0.0, 1.0);
    c.progress_max = std::clamp(c.progress_max, 0.0, 1.0);
    c.state_change = std::clamp(c.state_change, 0.0, 100.0);
    c.state_idle   = std::clamp(c.state_idle, 0.0, 100.0);
    c.state_sync   = std::clamp(c.state_sync, 0.0, 100.0);

    c.iter_log_percent = std::clamp(c.iter_log_percent, 0.0, 100.0);
    c.msg_every_ticks  = std::max(1, c.msg_every_ticks);
    c.max_log_lines    = std::clamp(c.max_log_lines, 10, 5000);

    c.chart_percent = std::clamp(c.chart_percent, 10.0, 90.0);
}

}  // namespace

std::string config_path() {
    const char* xdg = std::getenv("XDG_CONFIG_HOME");
    std::string dir;
    if (xdg && *xdg) {
        dir = xdg;
    } else {
        const char* home = std::getenv("HOME");
        dir = std::string(home && *home ? home : ".") + "/.config";
    }
    return dir + "/fake-hp-run.toml";
}

std::string load_config(const std::string& path, Config& c) {
    namespace fs = std::filesystem;
    std::error_code ec;
    bool existed = fs::exists(path, ec);

    if (!existed) {
        fs::create_directories(fs::path(path).parent_path(), ec);
        std::ofstream out(path);
        if (out) out << kDefaultToml;
        if (!out) return "config: cannot create " + pretty_path(path) + ", using defaults";
    }

    std::ifstream in(path);
    if (!in) return "config: cannot read " + pretty_path(path) + ", using defaults";

    auto kv = parse_toml(in);
    c.job_id           = get_int(kv, "job.id",       c.job_id);
    c.workers          = get_int(kv, "job.workers",  c.workers);
    c.tick_ms          = get_int(kv, "job.tick_ms",  c.tick_ms);
    c.download_gib     = get_num(kv, "download.size_gib",        c.download_gib);
    c.download_min     = get_num(kv, "download.speed_min_mib_s", c.download_min);
    c.download_max     = get_num(kv, "download.speed_max_mib_s", c.download_max);
    c.download_start   = get_num(kv, "download.start_percent",   c.download_start);
    c.cpu_min          = get_num(kv, "cpu.percent_min", c.cpu_min);
    c.cpu_max          = get_num(kv, "cpu.percent_max", c.cpu_max);
    c.cpu_smoothing    = get_num(kv, "cpu.smoothing",   c.cpu_smoothing);
    c.cpu_jitter       = get_num(kv, "cpu.jitter",      c.cpu_jitter);
    c.temp_min         = get_num(kv, "cpu.temperature.min", c.temp_min);
    c.temp_max         = get_num(kv, "cpu.temperature.max", c.temp_max);
    c.temp_smoothing   = get_num(kv, "cpu.temperature.smoothing", c.temp_smoothing);
    c.temp_jitter      = get_num(kv, "cpu.temperature.jitter",    c.temp_jitter);
    c.power_min        = get_num(kv, "power.min_w", c.power_min);
    c.power_max        = get_num(kv, "power.max_w", c.power_max);
    c.gflops_min       = get_num(kv, "gflops.min", c.gflops_min);
    c.gflops_max       = get_num(kv, "gflops.max", c.gflops_max);
    c.progress_min     = get_num(kv, "workers.progress_min", c.progress_min);
    c.progress_max     = get_num(kv, "workers.progress_max", c.progress_max);
    c.state_change     = get_num(kv, "workers.state_change_percent", c.state_change);
    c.state_idle       = get_num(kv, "workers.idle_percent", c.state_idle);
    c.state_sync       = get_num(kv, "workers.sync_percent", c.state_sync);
    c.iter_log_percent = get_num(kv, "log.iter_log_percent", c.iter_log_percent);
    c.msg_every_ticks  = get_int(kv, "log.message_every_ticks", c.msg_every_ticks);
    c.max_log_lines    = get_int(kv, "log.max_lines", c.max_log_lines);
    c.chart_percent    = get_num(kv, "ui.chart_percent", c.chart_percent);
    sanitize(c);

    return existed ? "config: loaded " + pretty_path(path)
                   : "config: created " + pretty_path(path);
}
