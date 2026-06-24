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

  sc_mt_config.h -- Multithreading configuration for SystemC kernel.

  Original Author: Sisyphus, 2026-06-24

 *****************************************************************************/

#ifndef SC_MT_CONFIG_H
#define SC_MT_CONFIG_H

// Thread-local storage keyword selection
#if __cplusplus >= 201103L
  #define SC_THREAD_LOCAL thread_local
#elif defined(__GNUC__)
  #define SC_THREAD_LOCAL __thread
#elif defined(_MSC_VER)
  #define SC_THREAD_LOCAL __declspec(thread)
#else
  #error "Thread-local storage not supported on this platform"
#endif

// Default color value: -1 means no parallel execution (backward compatible)
#define SC_MT_DEFAULT_COLOR (-1)

// Maximum number of worker threads supported
#define SC_MT_MAX_THREADS   64

#endif // SC_MT_CONFIG_H
