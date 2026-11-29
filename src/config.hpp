#pragma once

#include <string>

// 程序的全部可配置项。缺失的键使用这里的默认值。
struct Config {
    int    job_id  = 1337;
    int    workers = 32;
    int    tick_ms = 100;    // 刷新间隔

    // 模拟下载
    double download_gib     = 32.6;
    double download_min     = 16.0;   // 下载速度范围 (MiB/s)
    double download_max     = 32.0;
    double download_start   = 5.8;    // 启动时已完成百分比

    // CPU 占用百分比：范围宽、波动大
    double cpu_min          = 55.0;
    double cpu_max          = 100.0;
    double cpu_smoothing    = 0.65;   // 0..1，越大波动越剧烈
    double cpu_jitter       = 6.0;    // 每次叠加的随机抖动（百分点）

    // CPU 温度：范围窄、变化平缓
    double temp_min         = 45.0;
    double temp_max         = 85.0;
    double temp_smoothing   = 0.04;   // 0..1，越小越平缓
    double temp_jitter      = 0.15;   // 每次叠加的随机抖动（摄氏度）

    // 功耗 / 算力：随负载在范围内变化
    double power_min        = 180.0;  // W
    double power_max        = 500.0;
    double gflops_min       = 4.0e14;
    double gflops_max       = 1.2e15;

    // worker 模拟
    double progress_min     = 0.008;  // 每 tick 进度增量
    double progress_max     = 0.050;
    double state_change     = 2.0;    // 每 tick 切换状态的概率 (%)
    double state_idle       = 33.0;   // 切换后进入 IDL 的概率 (%)
    double state_sync       = 33.0;   // 切换后进入 SYN 的概率 (%)

    // 日志
    double iter_log_percent = 20.0;   // 每次迭代完成时记录日志的概率 (%)
    int    msg_every_ticks  = 13;     // 定期消息间隔（tick）
    int    max_log_lines    = 300;    // 日志缓存行数

    // 布局
    double chart_percent    = 55.0;   // 图表占可伸缩空间的比例 (%)
};

// 优先 $XDG_CONFIG_HOME/fake-hp-run.toml，否则 ~/.config/fake-hp-run.toml
std::string config_path();

// 读取配置；文件不存在时写出带注释的默认配置。
// 返回一行用于界面日志的说明。
std::string load_config(const std::string& path, Config& c);
