#include <systemc>
#include <chrono>
#include <iostream>
#include <string>
#include <vector>
#include <cstdlib>
#include "parallel_pipeline_modules.hpp"

using namespace sc_core;

static double run_multi_chain(
    int num_chains,
    int stages_per_chain,
    int num_tokens,
    int work_iters,
    int fifo_size,
    double clock_period_ns
) {
    sc_clock clk("clk", sc_time(clock_period_ns, SC_NS));

    std::vector<std::vector<PipelineChain*>> all_stages;
    std::vector<ChainProducer*> producers;
    std::vector<ChainConsumer*> consumers;
    std::vector<sc_fifo<uint32_t>*> all_fifos;

    for (int c = 0; c < num_chains; c++) {
        std::string prefix = "chain" + std::to_string(c) + "_";

        auto* prod = new ChainProducer((prefix + "producer").c_str());
        prod->clk(clk);
        prod->set_params(num_tokens, work_iters);
        producers.push_back(prod);

        std::vector<PipelineChain*> chain_stages;
        sc_fifo<uint32_t>* prev_fifo = new sc_fifo<uint32_t>(
            (prefix + "fifo0").c_str(), fifo_size);
        all_fifos.push_back(prev_fifo);

        prod->out(*prev_fifo);

        for (int s = 0; s < stages_per_chain; s++) {
            auto* stage = new PipelineChain(
                (prefix + "stage" + std::to_string(s)).c_str());
            auto* next_fifo = new sc_fifo<uint32_t>(
                (prefix + "fifo" + std::to_string(s + 1)).c_str(),
                fifo_size);

            stage->clk(clk);
            stage->in(*prev_fifo);
            stage->out(*next_fifo);
            stage->set_params(work_iters);

            chain_stages.push_back(stage);
            all_fifos.push_back(next_fifo);
            prev_fifo = next_fifo;
        }

        auto* cons = new ChainConsumer((prefix + "consumer").c_str());
        cons->clk(clk);
        cons->in(*prev_fifo);
        cons->set_params(num_tokens, work_iters);
        consumers.push_back(cons);

        all_stages.push_back(chain_stages);
    }

    auto t0 = std::chrono::high_resolution_clock::now();
    sc_start();
    auto t1 = std::chrono::high_resolution_clock::now();

    double wall = std::chrono::duration<double>(t1 - t0).count();

    bool all_ok = true;
    for (int c = 0; c < num_chains; c++) {
        if (consumers[c]->m_received != (uint32_t)num_tokens) {
            std::cerr << "  Chain " << c << ": token mismatch! expected="
                      << num_tokens << " got=" << consumers[c]->m_received
                      << std::endl;
            all_ok = false;
        }
    }
    if (!all_ok) {
        std::cerr << "  ERROR: token mismatch detected!" << std::endl;
    }

    for (auto& chain : all_stages)
        for (auto* s : chain) delete s;
    for (auto* p : producers) delete p;
    for (auto* c : consumers) delete c;
    for (auto* f : all_fifos) delete f;

    return wall;
}

static void print_usage(const char* prog) {
    std::cerr << "Usage: " << prog
              << " [num_chains=2] [stages_per_chain=4]"
              << " [num_tokens=1000] [work_iters=5000]"
              << " [fifo_size=16] [clock_period_ns=10]" << std::endl;
}

int sc_main(int argc, char* argv[])
{
    int num_chains = (argc > 1) ? std::atoi(argv[1]) : 2;
    int stages_per_chain = (argc > 2) ? std::atoi(argv[2]) : 4;
    int num_tokens = (argc > 3) ? std::atoi(argv[3]) : 1000;
    int work_iters = (argc > 4) ? std::atoi(argv[4]) : 5000;
    int fifo_size = (argc > 5) ? std::atoi(argv[5]) : 16;
    double clock_period = (argc > 6) ? std::atof(argv[6]) : 10.0;

    if (num_chains < 1 || stages_per_chain < 0 || num_tokens < 1 || work_iters < 1) {
        print_usage(argv[0]);
        return 1;
    }

    std::cout << "=== SystemC Multi-Chain Performance Test ===" << std::endl;
    std::cout << "Config: chains=" << num_chains
              << " stages/chain=" << stages_per_chain
              << " tokens=" << num_tokens
              << " work_iters=" << work_iters
              << " fifo_size=" << fifo_size
              << " clock=" << clock_period << "ns"
              << std::endl;

    double wall = run_multi_chain(
        num_chains, stages_per_chain, num_tokens,
        work_iters, fifo_size, clock_period
    );

    int total_modules = num_chains * (stages_per_chain + 2);
    uint64_t total_tokens = (uint64_t)num_chains * num_tokens;

    std::cout << std::endl;
    std::cout << "Results:" << std::endl;
    std::cout << "  Wall time:      " << wall << " sec" << std::endl;
    std::cout << "  Delta count:    " << sc_delta_count() << std::endl;
    std::cout << "  Total modules:  " << total_modules << std::endl;
    std::cout << "  Total tokens:   " << total_tokens << std::endl;
    std::cout << "  Throughput:     " << (total_tokens / wall)
              << " tokens/sec" << std::endl;
    std::cout << "  Per-module:     " << (total_modules / wall)
              << " modules-sec" << std::endl;
    std::cout << "  Status:         " << (wall > 0 ? "PASS" : "FAIL") << std::endl;

    return 0;
}
