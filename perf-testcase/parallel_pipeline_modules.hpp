#ifndef PARALLEL_PIPELINE_MODULES_HPP
#define PARALLEL_PIPELINE_MODULES_HPP

#include <systemc>
#include "heavy_work.hpp"
#include "module_logger.hpp"

using namespace sc_core;

SC_MODULE(PipelineChain)
{
    sc_in<bool> clk;
    sc_fifo_in<uint32_t> in;
    sc_fifo_out<uint32_t> out;

    uint32_t m_work_iters;
    uint32_t m_processed;
    uint32_t m_pending_data;
    bool m_has_pending;

    SC_CTOR(PipelineChain) : m_work_iters(0), m_processed(0),
                             m_pending_data(0), m_has_pending(false) {
        SC_METHOD(process);
        sensitive << clk.pos();
        dont_initialize();
    }

    void set_params(uint32_t work_iters) {
        m_work_iters = work_iters;
    }

    void start_of_simulation() override {
        m_processed = 0;
        m_has_pending = false;
    }

    void process() {
        if (m_has_pending) {
            if (out.nb_write(m_pending_data)) {
                MT_LOG("WRITE", m_pending_data, m_processed);
                m_has_pending = false;
                m_processed++;
            }
            return;
        }

        uint32_t data;
        if (!in.nb_read(data)) return;
        MT_LOG("READ", data, m_processed);

        heavy_work(m_work_iters);

        if (out.nb_write(data)) {
            MT_LOG("WRITE", data, m_processed);
            m_processed++;
        } else {
            m_pending_data = data;
            m_has_pending = true;
        }
    }

    void end_of_simulation() override {
        std::cout << "[" << name() << "] processed " << m_processed << " tokens" << std::endl;
    }
};

SC_MODULE(ChainProducer)
{
    sc_in<bool> clk;
    sc_fifo_out<uint32_t> out;

    uint32_t m_tokens;
    uint32_t m_counter;
    uint32_t m_work_iters;

    SC_CTOR(ChainProducer) : m_tokens(0), m_counter(0), m_work_iters(0) {
        SC_METHOD(process);
        sensitive << clk.pos();
        dont_initialize();
    }

    void set_params(uint32_t tokens, uint32_t work_iters) {
        m_tokens = tokens;
        m_work_iters = work_iters;
    }

    void start_of_simulation() override {
        m_counter = 0;
    }

    void process() {
        if (m_counter >= m_tokens) return;
        heavy_work(m_work_iters);
        if (out.nb_write(m_counter)) {
            MT_LOG("PRODUCE", m_counter, m_counter);
            m_counter++;
        }
    }

    void end_of_simulation() override {
        std::cout << "[" << name() << "] produced " << m_counter << " tokens" << std::endl;
    }
};

SC_MODULE(ChainConsumer)
{
    sc_in<bool> clk;
    sc_fifo_in<uint32_t> in;

    uint32_t m_received;
    uint32_t m_expected;
    uint32_t m_work_iters;

    SC_CTOR(ChainConsumer) : m_received(0), m_expected(0), m_work_iters(0) {
        SC_METHOD(process);
        sensitive << clk.pos();
        dont_initialize();
    }

    void set_params(uint32_t expected, uint32_t work_iters) {
        m_expected = expected;
        m_work_iters = work_iters;
    }

    void start_of_simulation() override {
        m_received = 0;
    }

    void process() {
        uint32_t data;
        if (!in.nb_read(data)) return;
        MT_LOG("CONSUME", data, m_received);
        heavy_work(m_work_iters);
        m_received++;
        if (m_expected > 0 && m_received >= m_expected) {
            sc_stop();
        }
    }

    void end_of_simulation() override {
        std::cout << "[" << name() << "] received " << m_received << " tokens" << std::endl;
    }
};

#endif
