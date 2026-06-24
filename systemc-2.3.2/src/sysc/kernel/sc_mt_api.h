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

  sc_mt_api.h -- Public multithreading API for SystemC.

  Original Author: Sisyphus, 2026-06-24

 *****************************************************************************/

#ifndef SC_MT_API_H
#define SC_MT_API_H

#include "sysc/kernel/sc_simcontext.h"

namespace sc_core {

// Set the maximum number of worker threads for parallel execution.
// Must be called before sc_start(). When set to 0 (default), the kernel
// runs in traditional single-threaded mode.
inline void set_max_thread(int max_threads)
{
    sc_get_curr_simcontext()->set_max_thread(max_threads);
}

// Get the current maximum number of worker threads.
inline int get_max_thread()
{
    return sc_get_curr_simcontext()->get_max_thread();
}

} // namespace sc_core

#endif // SC_MT_API_H
