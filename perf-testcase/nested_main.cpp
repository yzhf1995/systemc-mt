#include <systemc>
#include <chrono>
#include <iostream>
#include <string>
#include <vector>
#include <cstdlib>
#include "sysc/kernel/sc_mt_api.h"
#include "nested_modules.hpp"

using namespace sc_core;

struct NestedStats {
    double wall_time_sec;
    uint64_t delta_count;
    uint32_t total_tokens;
    bool color_propagation_ok;
};

static NestedStats run_nested_test(
    int num_pipelines,
    int tokens_per_pipeline,
    int work_iters,
    double clock_period_ns
) {
    sc_clock clk("clk", sc_time(clock_period_ns, SC_NS));

    std::vector<TopLevelPipeline*> pipelines;

    for (int c = 0; c < num_pipelines; c++) {
        std::string name = "pipe" + std::to_string(c);
        auto* pipe = new TopLevelPipeline(name.c_str());
        pipe->clk(clk);
        pipe->set_params(tokens_per_pipeline, work_iters);
        pipe->set_parallel_color(c);
        pipelines.push_back(pipe);
    }

    bool color_ok = true;
    for (int c = 0; c < num_pipelines; c++) {
        TopLevelPipeline* pipe = pipelines[c];
        if (pipe->get_parallel_color() != c) { color_ok = false; break; }
        if (pipe->producer.get_parallel_color() != c) { color_ok = false; break; }
        if (pipe->stage0.get_parallel_color() != c) { color_ok = false; break; }
        if (pipe->stage0.worker_a.get_parallel_color() != c) { color_ok = false; break; }
        if (pipe->stage0.worker_b.get_parallel_color() != c) { color_ok = false; break; }
        if (pipe->stage1.get_parallel_color() != c) { color_ok = false; break; }
        if (pipe->stage1.worker_a.get_parallel_color() != c) { color_ok = false; break; }
        if (pipe->stage1.worker_b.get_parallel_color() != c) { color_ok = false; break; }
        if (pipe->consumer.get_parallel_color() != c) { color_ok = false; break; }
    }

    set_max_thread(num_pipelines);

    auto t0 = std::chrono::high_resolution_clock::now();
    sc_start();
    auto t1 = std::chrono::high_resolution_clock::now();

    NestedStats stats;
    stats.wall_time_sec = std::chrono::duration<double>(t1 - t0).count();
    stats.delta_count = sc_delta_count();
    stats.total_tokens = pipelines[0]->consumer.m_received;
    stats.color_propagation_ok = color_ok;

    for (auto* p : pipelines) delete p;

    return stats;
}

static NestedStats run_nested_override_test(
    int num_pipelines,
    int tokens_per_pipeline,
    int work_iters,
    double clock_period_ns
) {
    sc_clock clk("clk", sc_time(clock_period_ns, SC_NS));

    std::vector<TopLevelPipeline*> pipelines;

    for (int c = 0; c < num_pipelines; c++) {
        std::string name = "pipe" + std::to_string(c);
        auto* pipe = new TopLevelPipeline(name.c_str());
        pipe->clk(clk);
        pipe->set_params(tokens_per_pipeline, work_iters);

        pipe->stage1.set_parallel_color((c + 1) % num_pipelines);
        pipe->set_parallel_color(c);

        pipelines.push_back(pipe);
    }

    bool color_ok = true;
    for (int c = 0; c < num_pipelines; c++) {
        TopLevelPipeline* pipe = pipelines[c];
        if (pipe->get_parallel_color() != c) { color_ok = false; break; }
        if (pipe->producer.get_parallel_color() != c) { color_ok = false; break; }
        if (pipe->stage0.get_parallel_color() != c) { color_ok = false; break; }
        if (pipe->stage0.worker_a.get_parallel_color() != c) { color_ok = false; break; }
        if (pipe->stage0.worker_b.get_parallel_color() != c) { color_ok = false; break; }
        int expected_stage1_color = (c + 1) % num_pipelines;
        if (pipe->stage1.get_parallel_color() != expected_stage1_color) { color_ok = false; break; }
        if (pipe->stage1.worker_a.get_parallel_color() != expected_stage1_color) { color_ok = false; break; }
        if (pipe->stage1.worker_b.get_parallel_color() != expected_stage1_color) { color_ok = false; break; }
        if (pipe->consumer.get_parallel_color() != c) { color_ok = false; break; }
    }

    set_max_thread(num_pipelines);

    auto t0 = std::chrono::high_resolution_clock::now();
    sc_start();
    auto t1 = std::chrono::high_resolution_clock::now();

    NestedStats stats;
    stats.wall_time_sec = std::chrono::duration<double>(t1 - t0).count();
    stats.delta_count = sc_delta_count();
    stats.total_tokens = pipelines[0]->consumer.m_received;
    stats.color_propagation_ok = color_ok;

    for (auto* p : pipelines) delete p;

    return stats;
}

int sc_main(int argc, char* argv[])
{
    int mode = (argc > 1) ? std::atoi(argv[1]) : 0;
    int num_pipelines = (argc > 2) ? std::atoi(argv[2]) : 2;
    int tokens = (argc > 3) ? std::atoi(argv[3]) : 100;
    int work_iters = (argc > 4) ? std::atoi(argv[4]) : 10000;
    double clock_period = (argc > 5) ? std::atof(argv[5]) : 10.0;

    if (mode == 0) {
        std::cout << "=== Nested Module Color Propagation Test ===" << std::endl;
        std::cout << "Config: pipelines=" << num_pipelines
                  << " tokens=" << tokens
                  << " work_iters=" << work_iters << std::endl;

        NestedStats stats = run_nested_test(
            num_pipelines, tokens, work_iters, clock_period);

        std::cout << std::endl << "Results:" << std::endl;
        std::cout << "  Wall time:     " << stats.wall_time_sec << " sec" << std::endl;
        std::cout << "  Delta count:   " << stats.delta_count << std::endl;
        std::cout << "  Tokens:        " << stats.total_tokens
                  << " (expected " << tokens << ")" << std::endl;
        std::cout << "  Color prop:    " << (stats.color_propagation_ok ? "OK" : "FAIL") << std::endl;

        if (!stats.color_propagation_ok) {
            std::cerr << "  ERROR: color propagation failed!" << std::endl;
            return 1;
        }
        if ((int)stats.total_tokens != tokens) {
            std::cerr << "  ERROR: token mismatch!" << std::endl;
            return 1;
        }
        std::cout << "  Status:        PASS" << std::endl;
        return 0;
    } else {
        std::cout << "=== Nested Module Color Override Test ===" << std::endl;
        std::cout << "Config: pipelines=" << num_pipelines
                  << " tokens=" << tokens
                  << " work_iters=" << work_iters << std::endl;
        std::cout << "  stage1 pre-assigned different color, parent should not override" << std::endl;

        NestedStats stats = run_nested_override_test(
            num_pipelines, tokens, work_iters, clock_period);

        std::cout << std::endl << "Results:" << std::endl;
        std::cout << "  Wall time:     " << stats.wall_time_sec << " sec" << std::endl;
        std::cout << "  Delta count:   " << stats.delta_count << std::endl;
        std::cout << "  Tokens:        " << stats.total_tokens
                  << " (expected " << tokens << ")" << std::endl;
        std::cout << "  Color prop:    " << (stats.color_propagation_ok ? "OK" : "FAIL") << std::endl;

        if (!stats.color_propagation_ok) {
            std::cerr << "  ERROR: color override test failed!" << std::endl;
            return 1;
        }
        std::cout << "  Status:        PASS" << std::endl;
        return 0;
    }
}
