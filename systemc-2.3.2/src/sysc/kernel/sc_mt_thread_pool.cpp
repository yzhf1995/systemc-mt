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

  sc_mt_thread_pool.cpp -- Thread pool implementation for parallel SC_METHOD.

  Original Author: Sisyphus, 2026-06-24

 *****************************************************************************/

#include "sysc/kernel/sc_mt_thread_pool.h"
#include "sysc/kernel/sc_simcontext.h"
#include "sysc/kernel/sc_simcontext_int.h"
#include "sysc/kernel/sc_method_process.h"

namespace sc_core {

// Worker thread context
struct sc_mt_worker_ctx
{
    sc_mt_thread_pool* pool;
    int                thread_idx;  // 0-based worker index
};

// Worker thread main loop
#if !defined(WIN32) && !defined(_WIN32)
void*
sc_mt_thread_pool::worker_main(void* arg)
#else
DWORD WINAPI
sc_mt_thread_pool::worker_main(LPVOID arg)
#endif
{
    sc_mt_worker_ctx* ctx = static_cast<sc_mt_worker_ctx*>(arg);
    sc_mt_thread_pool* pool = ctx->pool;
    int my_idx = ctx->thread_idx;
    int my_color = pool->worker_color(my_idx);
    sc_simcontext* simc = ctx->pool->m_simc;

    while (true)
    {
        // Wait for work signal
#if !defined(WIN32) && !defined(_WIN32)
        sem_wait(&pool->m_work_sem);
#else
        WaitForSingleObject(pool->m_work_sem, INFINITE);
#endif

        if (pool->m_shutdown)
            break;

        // Execute all methods for our color
        sc_method_handle method_h;
        while ((method_h = simc->pop_runnable_method_color(my_color)) != 0)
        {
            if (!method_h->run_process())
            {
                pool->m_error = true;
                break;
            }
        }

        // Signal that we're done
        pool->barrier_wait();
    }

    delete ctx;

#if !defined(WIN32) && !defined(_WIN32)
    return 0;
#else
    return 0;
#endif
}

sc_mt_thread_pool::sc_mt_thread_pool(int num_threads, sc_simcontext* simc)
    : m_num_threads(num_threads), m_simc(simc),
      m_barrier(num_threads + 1),  // +1 for main thread
      m_error(false), m_shutdown(false), m_active_workers(0)
{
#if !defined(WIN32) && !defined(_WIN32)
    sem_init(&m_work_sem, 0, 0);
    sem_init(&m_done_sem, 0, 0);
#else
    m_work_sem = CreateSemaphore(0, 0, SC_MT_MAX_THREADS, 0);
    m_done_sem = CreateSemaphore(0, 0, SC_MT_MAX_THREADS, 0);
#endif

    // Create worker threads (indices 0..num_threads-1)
    for (int i = 0; i < m_num_threads; i++)
    {
        sc_mt_worker_ctx* ctx = new sc_mt_worker_ctx;
        ctx->pool = this;
        ctx->thread_idx = i;
#if !defined(WIN32) && !defined(_WIN32)
        pthread_create(&m_threads[i], 0, worker_main, ctx);
#else
        m_threads[i] = CreateThread(0, 0, worker_main, ctx, 0, 0);
#endif
    }
}

sc_mt_thread_pool::~sc_mt_thread_pool()
{
    m_shutdown = true;

    // Wake all workers so they can exit
    for (int i = 0; i < m_num_threads; i++)
    {
#if !defined(WIN32) && !defined(_WIN32)
        sem_post(&m_work_sem);
#else
        ReleaseSemaphore(m_work_sem, 1, 0);
#endif
    }

    // Join all threads
    for (int i = 0; i < m_num_threads; i++)
    {
#if !defined(WIN32) && !defined(_WIN32)
        pthread_join(m_threads[i], 0);
#else
        WaitForSingleObject(m_threads[i], INFINITE);
        CloseHandle(m_threads[i]);
#endif
    }

#if !defined(WIN32) && !defined(_WIN32)
    sem_destroy(&m_work_sem);
    sem_destroy(&m_done_sem);
#else
    CloseHandle(m_work_sem);
    CloseHandle(m_done_sem);
#endif
}

void
sc_mt_thread_pool::execute_parallel()
{
    m_error = false;
    for (int i = 0; i < m_num_threads; i++)
    {
#if !defined(WIN32) && !defined(_WIN32)
        sem_post(&m_work_sem);
#else
        ReleaseSemaphore(m_work_sem, 1, 0);
#endif
    }
    barrier_wait();
}

void
sc_mt_thread_pool::signal_workers()
{
    m_error = false;
    for (int i = 0; i < m_num_threads; i++)
    {
#if !defined(WIN32) && !defined(_WIN32)
        sem_post(&m_work_sem);
#else
        ReleaseSemaphore(m_work_sem, 1, 0);
#endif
    }
}

void
sc_mt_thread_pool::wait_for_workers()
{
    barrier_wait();
}

void
sc_mt_thread_pool::barrier_wait()
{
    m_barrier.wait();
}

} // namespace sc_core
