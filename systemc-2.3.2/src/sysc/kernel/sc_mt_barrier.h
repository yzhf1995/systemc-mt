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

  sc_mt_barrier.h -- Reusable barrier synchronization primitive for MT kernel.

  Original Author: Sisyphus, 2026-06-24

 *****************************************************************************/

#ifndef SC_MT_BARRIER_H
#define SC_MT_BARRIER_H

#include "sysc/kernel/sc_cmnhdr.h"

#if !defined(WIN32) && !defined(_WIN32)
#  include <pthread.h>
#endif

namespace sc_core {

// ----------------------------------------------------------------------------
//  CLASS : sc_mt_barrier
//
//  Reusable barrier for synchronizing worker threads.
//  Based on pthread_mutex_t + pthread_cond_t with generation counter.
// ----------------------------------------------------------------------------
class sc_mt_barrier
{
public:
    explicit sc_mt_barrier(int count)
        : m_threshold(count), m_waiting(0), m_generation(0)
    {
#if defined(WIN32) || defined(_WIN32)
        InitializeCriticalSection(&m_mutex);
        InitializeConditionVariable(&m_cond);
#else
        pthread_mutex_init(&m_mutex, 0);
        pthread_cond_init(&m_cond, 0);
#endif
    }

    ~sc_mt_barrier()
    {
#if defined(WIN32) || defined(_WIN32)
        DeleteCriticalSection(&m_mutex);
#else
        pthread_mutex_destroy(&m_mutex);
        pthread_cond_destroy(&m_cond);
#endif
    }

    // Wait at the barrier. Blocks until all N threads have arrived.
    void wait()
    {
#if defined(WIN32) || defined(_WIN32)
        EnterCriticalSection(&m_mutex);
        int gen = m_generation;
        if (++m_waiting >= m_threshold) {
            m_generation++;
            m_waiting = 0;
            WakeAllConditionVariable(&m_cond);
        } else {
            while (gen == m_generation)
                SleepConditionVariableCS(&m_cond, &m_mutex, INFINITE);
        }
        LeaveCriticalSection(&m_mutex);
#else
        pthread_mutex_lock(&m_mutex);
        int gen = m_generation;
        if (++m_waiting >= m_threshold) {
            m_generation++;
            m_waiting = 0;
            pthread_cond_broadcast(&m_cond);
        } else {
            while (gen == m_generation)
                pthread_cond_wait(&m_cond, &m_mutex);
        }
        pthread_mutex_unlock(&m_mutex);
#endif
    }

private:
    int m_threshold;    // Number of threads to wait for
    int m_waiting;      // Number currently waiting
    int m_generation;   // Generation counter for reusability
#if defined(WIN32) || defined(_WIN32)
    CRITICAL_SECTION m_mutex;
    CONDITION_VARIABLE m_cond;
#else
    pthread_mutex_t m_mutex;
    pthread_cond_t  m_cond;
#endif

    // disabled
    sc_mt_barrier(const sc_mt_barrier&);
    sc_mt_barrier& operator=(const sc_mt_barrier&);
};

} // namespace sc_core

#endif // SC_MT_BARRIER_H
