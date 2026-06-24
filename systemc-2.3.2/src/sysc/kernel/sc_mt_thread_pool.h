/*****************************************************************************

  Licensed to Accellera Systems Initiative Inc. (Accellera) under one or
  more contributor license agreements.  See the NOTICE file distributed
  with this work for additional information regarding copyright ownership.
  Accellera licenses this file to you under the Apache License, Version 2.0
  (the "License"); you may not use this file except in compliance with
  the License.  You may obtain a copy of the License at

    http://www.apache.org/licenses/LICENSE-2.0

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or
  implied.  See the License for the specific language governing
  permissions and limitations under the License.

 *****************************************************************************/

/*****************************************************************************

  sc_mt_thread_pool.h -- Thread pool for parallel SC_METHOD execution.

  Original Author: Sisyphus, 2026-06-24

 *****************************************************************************/

#ifndef SC_MT_THREAD_POOL_H
#define SC_MT_THREAD_POOL_H

#include "sysc/kernel/sc_cmnhdr.h"
#include "sysc/kernel/sc_mt_config.h"
#include "sysc/kernel/sc_mt_barrier.h"

#if !defined(WIN32) && !defined(_WIN32)
#  include <pthread.h>
#  include <semaphore.h>
#else
#  include <windows.h>
#endif

namespace sc_core {

// Forward declarations
class sc_simcontext;
class sc_method_process;

// ----------------------------------------------------------------------------
//  CLASS : sc_mt_thread_pool
//
//  Manages worker threads for parallel SC_METHOD execution.
//  Each worker thread processes methods from its assigned color queue.
// ----------------------------------------------------------------------------
class sc_mt_thread_pool
{
public:
    sc_mt_thread_pool(int num_threads, sc_simcontext* simc);
    ~sc_mt_thread_pool();

    // Execute methods in parallel across worker threads.
    // Each worker pops from its color's queue and runs methods until empty.
    // Main thread participates as worker 0 (color -1).
    // Returns when all workers have finished their queues.
    void execute_parallel();
    void signal_workers();
    void wait_for_workers();

    // Barrier synchronization - called by main thread to wait for all workers
    void barrier_wait();

    // Check if any worker encountered an error
    bool has_error() const { return m_error; }

    int num_threads() const { return m_num_threads; }

    // Called by worker threads to get their assigned color
    int worker_color(int thread_idx) const { return thread_idx; }

private:
    int              m_num_threads;
    sc_simcontext*   m_simc;
    sc_mt_barrier    m_barrier;
    bool             m_error;
    bool             m_shutdown;

#if !defined(WIN32) && !defined(_WIN32)
    pthread_t        m_threads[SC_MT_MAX_THREADS];
    sem_t            m_work_sem;       // Signal workers to start
    sem_t            m_done_sem;       // Workers signal completion
#else
    HANDLE           m_threads[SC_MT_MAX_THREADS];
    HANDLE           m_work_sem;
    HANDLE           m_done_sem;
#endif

    int              m_active_workers;  // Number of workers currently active

    // Worker thread entry point
#if !defined(WIN32) && !defined(_WIN32)
    static void* worker_main(void* arg);
#else
    static DWORD WINAPI worker_main(LPVOID arg);
#endif

    // Disabled
    sc_mt_thread_pool(const sc_mt_thread_pool&);
    sc_mt_thread_pool& operator=(const sc_mt_thread_pool&);
};

} // namespace sc_core

#endif // SC_MT_THREAD_POOL_H
