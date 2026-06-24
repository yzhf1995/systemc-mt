#include <systemc>
#include <chrono>
#include <iostream>
#include <string>
#include <vector>
#include <cstdlib>
#include "sysc/kernel/sc_mt_api.h"
#include "parallel_pipeline_modules.hpp"

using namespace sc_core;

struct SimStats {
    double wall_time_sec;
    uint64_t delta_count;
    uint64_t total_tokens;
};

static SimStats run_simulation(
    int num_chains,
    int stages_per_chain,
    int tokens_per_chain,
    int work_iters,
    int fifo_size,
    double clock_period_ns
) {
    sc_clock clk("clk", sc_time(clock_period_ns, SC_NS));

    std::vector<ChainProducer*> producers;
    std::vector<std::vector<PipelineChain*>> chains;
    std::vector<ChainConsumer*> consumers;
    std::vector<sc_fifo<uint32_t>*> all_fifos;

    for (int c = 0; c < num_chains; c++) {
        std::string prefix = "chain" + std::to_string(c) + "_";

        auto* prod = new ChainProducer((prefix + "producer").c_str());
        prod->clk(clk);
        prod->set_params(tokens_per_chain, work_iters);
        prod->set_parallel_color(c % num_chains);
        producers.push_back(prod);

        std::vector<PipelineChain*> chain;

        sc_fifo<uint32_t>* prev_fifo = new sc_fifo<uint32_t>(
            (prefix + "fifo0").c_str(), fifo_size);
        all_fifos.push_back(prev_fifo);
        prod->out(*prev_fifo);

        for (int s = 0; s < stages_per_chain; s++) {
            auto* stage = new PipelineChain(
                (prefix + "stage" + std::to_string(s)).c_str());
            stage->clk(clk);
            stage->in(*prev_fifo);
            stage->set_params(work_iters);
            stage->set_parallel_color(c % num_chains);

            if (s < stages_per_chain - 1) {
                sc_fifo<uint32_t>* next_fifo = new sc_fifo<uint32_t>(
                    (prefix + "fifo" + std::to_string(s + 1)).c_str(), fifo_size);
                all_fifos.push_back(next_fifo);
                stage->out(*next_fifo);
                prev_fifo = next_fifo;
            } else {
                sc_fifo<uint32_t>* out_fifo = new sc_fifo<uint32_t>(
                    (prefix + "fifo_out").c_str(), fifo_size);
                all_fifos.push_back(out_fifo);
                stage->out(*out_fifo);
                prev_fifo = out_fifo;
            }

            chain.push_back(stage);
        }

        if (stages_per_chain == 0) {
            sc_fifo<uint32_t>* out_fifo = new sc_fifo<uint32_t>(
                (prefix + "fifo_out").c_str(), fifo_size);
            all_fifos.push_back(out_fifo);
            prod->out(*out_fifo);
            prev_fifo = out_fifo;
        }

        auto* cons = new ChainConsumer((prefix + "consumer").c_str());
        cons->clk(clk);
        cons->in(*prev_fifo);
        cons->set_params(tokens_per_chain, work_iters);
        cons->set_parallel_color(c % num_chains);
        consumers.push_back(cons);

        chains.push_back(chain);
    }

    set_max_thread(num_chains);

    auto t0 = std::chrono::high_resolution_clock::now();
    sc_start();
    auto t1 = std::chrono::high_resolution_clock::now();

    SimStats stats;
    stats.wall_time_sec = std::chrono::duration<double>(t1 - t0).count();
    stats.delta_count = sc_delta_count();

    stats.total_tokens = 0;
    for (auto* c : consumers) {
        stats.total_tokens += c->m_received;
    }

    for (auto& chain : chains)
        for (auto* s : chain) delete s;
    for (auto* p : producers) delete p;
    for (auto* c : consumers) delete c;
    for (auto* f : all_fifos) delete f;

    return stats;
}

static void print_usage(const char* prog) {
    std::cerr << "Usage: " << prog
              << " [num_chains=2] [stages_per_chain=4]"
              << " [tokens_per_chain=500] [work_iters=10000]"
              << " [fifo_size=16] [clock_period_ns=10]" << std::endl;
}

int sc_main(int argc, char* argv[])
{
    int num_chains = (argc > 1) ? std::atoi(argv[1]) : 2;
    int stages_per_chain = (argc > 2) ? std::atoi(argv[2]) : 4;
    int tokens_per_chain = (argc > 3) ? std::atoi(argv[3]) : 500;
    int work_iters = (argc > 4) ? std::atoi(argv[4]) : 10000;
    int fifo_size = (argc > 5) ? std::atoi(argv[5]) : 16;
    double clock_period = (argc > 6) ? std::atof(argv[6]) : 10.0;

    if (num_chains < 1 || stages_per_chain < 0 || tokens_per_chain < 1) {
        print_usage(argv[0]);
        return 1;
    }

    std::cout << "=== SystemC Parallel Pipeline Performance Test ===" << std::endl;
    std::cout << "Config: chains=" << num_chains
              << " stages/chain=" << stages_per_chain
              << " tokens/chain=" << tokens_per_chain
              << " work_iters=" << work_iters
              << " fifo_size=" << fifo_size
              << " clock=" << clock_period << "ns"
              << std::endl;

    SimStats stats = run_simulation(
        num_chains, stages_per_chain, tokens_per_chain,
        work_iters, fifo_size, clock_period
    );

    std::cout << std::endl;
    std::cout << "Results:" << std::endl;
    std::cout << "  Wall time:   " << stats.wall_time_sec << " sec" << std::endl;
    std::cout << "  Delta count: " << stats.delta_count << std::endl;
    std::cout << "  Total tokens: " << stats.total_tokens
              << " (expected " << (num_chains * tokens_per_chain) << ")" << std::endl;
    std::cout << "  Throughput:  " << (stats.total_tokens / stats.wall_time_sec)
              << " tokens/sec" << std::endl;
    std::cout << "  Modules:     " << num_chains * (stages_per_chain + 2)
              << " (" << num_chains << " chains x "
              << (stages_per_chain + 2) << " modules)" << std::endl;

    if ((int)stats.total_tokens != num_chains * tokens_per_chain) {
        std::cerr << "  ERROR: token mismatch!" << std::endl;
        return 1;
    }

    std::cout << "  Status:      PASS" << std::endl;
    return 0;
}
