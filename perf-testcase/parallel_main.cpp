#include <systemc>
#include <chrono>
#include <iostream>
#include <string>
#include <vector>
#include <cstdlib>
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
    std::vector<std::vector<sc_fifo<uint32_t>*>> all_fifos;
    uint64_t total_consumed = 0;

    for (int c = 0; c < num_chains; c++) {
        std::string prefix = "chain" + std::to_string(c) + "_";

        auto* prod = new ChainProducer((prefix + "producer").c_str());
        prod->clk(clk);
        prod->set_params(tokens_per_chain, work_iters);
        producers.push_back(prod);

        std::vector<PipelineChain*> chain;
        std::vector<sc_fifo<uint32_t>*> fifos;

        for (int s = 0; s < stages_per_chain; s++) {
            auto* fifo_in = new sc_fifo<uint32_t>(
                (prefix + "fifo" + std::to_string(s)).c_str(), fifo_size);
            fifos.push_back(fifo_in);

            if (s == 0) {
                prod->out(*fifo_in);
            }

            auto* stage = new PipelineChain(
                (prefix + "stage" + std::to_string(s)).c_str());
            stage->clk(clk);
            stage->in(*fifos[s]);
            stage->set_params(work_iters);

            if (s > 0) {
                stage->in(*fifos[s]);
            }

            if (s > 0) {
                chains[c-1].empty();
            }

            chain.push_back(stage);
        }

        auto* fifo_out = new sc_fifo<uint32_t>(
            (prefix + "fifo_out").c_str(), fifo_size);
        fifos.push_back(fifo_out);

        if (stages_per_chain > 0) {
            chain[0]->in(*fifos[0]);
            for (int s = 0; s < stages_per_chain - 1; s++) {
                chain[s]->out(*fifos[s + 1]);
                chain[s + 1]->in(*fifos[s + 1]);
            }
            chain[stages_per_chain - 1]->out(*fifo_out);
        } else {
            prod->out(*fifo_out);
        }

        auto* cons = new ChainConsumer((prefix + "consumer").c_str());
        cons->clk(clk);
        cons->in(*fifo_out);
        cons->set_params(tokens_per_chain, work_iters);
        consumers.push_back(cons);

        chains.push_back(chain);
        all_fifos.push_back(fifos);
    }

    auto t0 = std::chrono::high_resolution_clock::now();
    sc_start();
    auto t1 = std::chrono::high_resolution_clock::now();

    SimStats stats;
    stats.wall_time_sec = std::chrono::duration<double>(t1 - t0).count();
    stats.delta_count = sc_delta_count();

    stats.total_tokens = 0;
    for (auto* c : consumers) {
        stats.total_tokens += c->m_received;
        total_consumed += c->m_received;
    }

    for (auto& chain : chains)
        for (auto* s : chain) delete s;
    for (auto* p : producers) delete p;
    for (auto* c : consumers) delete c;
    for (auto& fifos : all_fifos)
        for (auto* f : fifos) delete f;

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
