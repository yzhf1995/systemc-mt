#include <systemc>
#include <chrono>
#include <iostream>
#include <string>
#include <vector>
#include <cstdlib>
#include <fstream>
#include "sysc/kernel/sc_mt_api.h"
#include "module_logger.hpp"
#include "parallel_pipeline_modules.hpp"

using namespace sc_core;

static void build_and_run(
    int num_chains, int stages_per_chain, int tokens_per_chain,
    int work_iters, int fifo_size, double clock_period_ns,
    bool use_mt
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
        if (use_mt) prod->set_parallel_color(c % num_chains);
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
            if (use_mt) stage->set_parallel_color(c % num_chains);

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

        auto* cons = new ChainConsumer((prefix + "consumer").c_str());
        cons->clk(clk);
        cons->in(*prev_fifo);
        cons->set_params(tokens_per_chain, work_iters);
        if (use_mt) cons->set_parallel_color(c % num_chains);
        consumers.push_back(cons);
        chains.push_back(chain);
    }

    if (use_mt) {
        set_max_thread(num_chains);
    }

    ModuleLogger::instance().enable();
    ModuleLogger::instance().clear();

    sc_start();

    ModuleLogger::instance().disable();
}

int sc_main(int argc, char* argv[])
{
    int mode = (argc > 1) ? std::atoi(argv[1]) : 0;
    int num_chains = (argc > 2) ? std::atoi(argv[2]) : 2;
    int stages = (argc > 3) ? std::atoi(argv[3]) : 3;
    int tokens = (argc > 4) ? std::atoi(argv[4]) : 50;
    int work_iters = (argc > 5) ? std::atoi(argv[5]) : 1000;
    int fifo_size = (argc > 6) ? std::atoi(argv[6]) : 16;
    double clock_period = (argc > 7) ? std::atof(argv[7]) : 10.0;
    std::string outfile = (argc > 8) ? argv[8] : "log.csv";

    if (mode < 0 || mode > 1 || num_chains < 1 || stages < 1 || tokens < 1) {
        std::cerr << "Usage: " << argv[0]
                  << " <mode: 0=seq 1=par> [chains=2] [stages=3] [tokens=50]"
                  << " [work=1000] [fifo=16] [clock=10] [outfile=log.csv]"
                  << std::endl;
        return 1;
    }

    bool use_mt = (mode == 1);

    std::cout << (use_mt ? "PARALLEL" : "SEQUENTIAL")
              << " chains=" << num_chains
              << " stages=" << stages
              << " tokens=" << tokens
              << " work=" << work_iters
              << std::endl;

    auto t0 = std::chrono::high_resolution_clock::now();
    build_and_run(num_chains, stages, tokens, work_iters,
                  fifo_size, clock_period, use_mt);
    auto t1 = std::chrono::high_resolution_clock::now();
    double wall = std::chrono::duration<double>(t1 - t0).count();

    size_t entries = ModuleLogger::instance().entries().size();
    ModuleLogger::instance().save_to_file(outfile);

    std::cout << "  Wall time: " << wall << " sec" << std::endl;
    std::cout << "  Log entries: " << entries << std::endl;
    std::cout << "  Saved to: " << outfile << std::endl;

    return 0;
}
