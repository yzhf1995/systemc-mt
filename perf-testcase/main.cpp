#include <systemc>
#include <chrono>
#include <iostream>
#include <string>
#include <vector>
#include <cstdlib>
#include <numeric>
#include <algorithm>
#include "pipeline_modules.hpp"

using namespace sc_core;

struct SimStats {
    double wall_time_sec;
    uint64_t delta_count;
    uint64_t tokens_produced;
    uint64_t tokens_consumed;
};

static SimStats run_simulation(
    int num_stages,
    int num_tokens,
    int work_iters,
    int fifo_size,
    double clock_period_ns
) {
    sc_clock clk("clk", sc_time(clock_period_ns, SC_NS));

    Producer producer("producer");
    sc_fifo<uint32_t> fifo0("fifo0", fifo_size);

    producer.clk(clk);
    producer.out(fifo0);
    producer.set_params(num_tokens, work_iters);

    std::vector<PipelineStage*> stages;
    std::vector<sc_fifo<uint32_t>*> fifos;
    fifos.push_back(&fifo0);

    for (int i = 0; i < num_stages; i++) {
        std::string sname = "stage" + std::to_string(i);
        auto* stage = new PipelineStage(sname.c_str());
        std::string fname = "fifo" + std::to_string(i + 1);
        auto* fifo = new sc_fifo<uint32_t>(fname.c_str(), fifo_size);

        stage->clk(clk);
        stage->in(*fifos[i]);
        stage->out(*fifo);
        stage->set_params(work_iters);

        stages.push_back(stage);
        fifos.push_back(fifo);
    }

    Consumer consumer("consumer");
    consumer.clk(clk);
    consumer.in(*fifos.back());
    consumer.set_params(num_tokens, work_iters);

    auto t0 = std::chrono::high_resolution_clock::now();
    sc_start();
    auto t1 = std::chrono::high_resolution_clock::now();

    SimStats stats;
    stats.wall_time_sec = std::chrono::duration<double>(t1 - t0).count();
    stats.delta_count = sc_delta_count();
    stats.tokens_produced = num_tokens;
    stats.tokens_consumed = consumer.m_received;

    for (auto* s : stages) delete s;
    for (size_t i = 1; i < fifos.size(); i++) delete fifos[i];

    return stats;
}

static void print_usage(const char* prog) {
    std::cerr << "Usage: " << prog
              << " [num_stages=4] [num_tokens=1000]"
              << " [work_iters=5000] [fifo_size=16]"
              << " [clock_period_ns=10]" << std::endl;
}

int sc_main(int argc, char* argv[])
{
    int num_stages = (argc > 1) ? std::atoi(argv[1]) : 4;
    int num_tokens = (argc > 2) ? std::atoi(argv[2]) : 1000;
    int work_iters = (argc > 3) ? std::atoi(argv[3]) : 5000;
    int fifo_size = (argc > 4) ? std::atoi(argv[4]) : 16;
    double clock_period = (argc > 5) ? std::atof(argv[5]) : 10.0;

    if (num_stages < 1 || num_tokens < 1 || work_iters < 1) {
        print_usage(argv[0]);
        return 1;
    }

    std::cout << "=== SystemC Pipeline Performance Test ===" << std::endl;
    std::cout << "Config: stages=" << num_stages
              << " tokens=" << num_tokens
              << " work_iters=" << work_iters
              << " fifo_size=" << fifo_size
              << " clock=" << clock_period << "ns"
              << std::endl;

    SimStats stats = run_simulation(
        num_stages, num_tokens, work_iters, fifo_size, clock_period
    );

    std::cout << std::endl;
    std::cout << "Results:" << std::endl;
    std::cout << "  Wall time:   " << stats.wall_time_sec << " sec" << std::endl;
    std::cout << "  Delta count: " << stats.delta_count << std::endl;
    std::cout << "  Tokens:      produced=" << stats.tokens_produced
              << " consumed=" << stats.tokens_consumed << std::endl;
    std::cout << "  Throughput:  " << (stats.tokens_consumed / stats.wall_time_sec)
              << " tokens/sec" << std::endl;

    if (stats.tokens_produced != stats.tokens_consumed) {
        std::cerr << "  ERROR: token mismatch!" << std::endl;
        return 1;
    }

    std::cout << "  Status:      PASS" << std::endl;
    return 0;
}
