# SystemC 多线程改造详细构建计划

## 1. 可行性评估结论

**结论: 有条件可行**

Oracle 分析确认初始构想的核心思路正确, 但需要附加约束条件:

### 可行的部分
- `set_max_thread()` 全局 API 可行
- `set_parallel_color(int tid_color)` 在 sc_module 上可行
- 基于 color 分配多线程并行执行 SC_METHOD 可行
- Delta cycle 屏障同步可行

### 需要附加的约束
1. **仅并行化 SC_METHOD 进程** — SC_THREAD/SC_CTHREAD 使用协程(cooperative scheduling), 并行化极其复杂, 不在第一期范围
2. **跨 color 的即时通知(immediate notify)需要特殊处理** — 建议第一期禁止跨 color 即时通知, 仅允许 delta 通知(SC_ZERO_TIME) 和定时通知
3. **共享内核状态需要线程局部化** — `m_curr_proc_info`, `m_current_writer` 必须改为 thread_local
4. **sc_fifo 的 `request_update()` 需要线程安全化** — 使用 per-thread update list 或 mutex
5. **SC_THREAD 进程继续在主线程顺序执行** — 不受多线程影响

### 不可行的部分
- SC_THREAD 的并行化 (协程模型本质上是 cooperative 的)
- 跨 color 即时通知的透明处理 (需要迭代重执行, 复杂度过高)
- 完全零用户代码影响 (用户需要理解 color 分配规则)

---

## 2. 架构设计

### 2.1 核心 API

```
// 全局 API (sc_simcontext.h)
void set_max_thread(int32_t max_threads);   // sc_start 前调用
int32_t get_max_thread();

// Module API (sc_module.h)
void sc_module::set_parallel_color(int32_t tid_color);  // sc_start 前调用
int32_t sc_module::get_parallel_color() const;
```

- color = -1 (默认): 不参与并行, 在主线程顺序执行 (向后兼容)
- color = 0, 1, 2, ...: 分配到对应工作线程并行执行
- 同一 color 的 module 在同一线程顺序执行, 保持原有时序

### 2.2 并行调度架构

```
crunch() 改造:

while (true) {
    // === EVALUATE PHASE (并行) ===
    m_execution_phase = phase_evaluate;

    // 1. toggle_methods() — 将 push queue 移到 pop queue
    m_runnable->toggle_methods();

    // 2. 按 color 分区 pop queue
    //    color -1 的方法 → 主线程队列
    //    color 0 的方法 → 线程0队列
    //    color 1 的方法 → 线程1队列
    //    ...
    partition_methods_by_color();

    // 3. 主线程执行 color=-1 的方法 (顺序)
    //    同时, 工作线程并行执行各自 color 的方法
    parallel_execute_methods();

    // 4. 屏障同步 — 等待所有线程完成
    barrier_wait();

    // 5. 检查是否有新的方法被推入 push queue (由即时通知触发)
    //    如果有, 重新分区并执行
    if (m_runnable->has_pushed_methods()) continue;

    // 6. 执行 SC_THREAD (主线程, 顺序, 不并行化)
    m_runnable->toggle_threads();
    thread_h = pop_runnable_thread();
    if (thread_h) m_cor_pkg->yield(thread_h->m_cor_p);

    if (m_runnable->is_empty()) break;

    // === UPDATE PHASE (顺序, 主线程) ===
    m_execution_phase = phase_update;
    m_prim_channel_registry->perform_update();

    // === NOTIFICATION PHASE (顺序, 主线程) ===
    m_execution_phase = phase_notify;
    trigger_delta_events();
}
```

### 2.3 线程局部状态

以下内核状态必须改为 thread_local:

| 状态字段 | 当前位置 | 改造方式 |
|---------|---------|---------|
| `m_curr_proc_info` | sc_simcontext | thread_local 指针, 每线程独立 |
| `m_current_writer` | sc_simcontext | thread_local, 随 set_curr_proc 设置 |
| `sc_curr_simcontext` | 全局指针 | 不变 (所有线程共享同一 simcontext) |

### 2.4 Runnable Queue 改造

```
当前: 单一 push/pop 队列 (链表)
改造: 按 color 分区的多队列

class sc_runnable {
    // 原有
    sc_method_handle m_methods_pop;      // color -1 (主线程)
    sc_method_handle m_methods_push_head;
    sc_method_handle m_methods_push_tail;

    // 新增: per-color pop 队列
    sc_method_handle m_methods_pop_per_color[MAX_THREADS];

    // 新增: per-color push 队列
    sc_method_handle m_methods_push_head_per_color[MAX_THREADS];
    sc_method_handle m_methods_push_tail_per_color[MAX_THREADS];

    // 新增: 按目标 color 推入对应队列
    void push_back_method_color(sc_method_handle, int color);
};
```

### 2.5 sc_fifo 线程安全

sc_fifo 的 `nb_read()` / `nb_write()` 需要保护以下共享状态:
- `m_buf`, `m_ri`, `m_wi`, `m_free` — 物理缓冲区
- `m_num_read`, `m_num_written` — 计数器
- `request_update()` — 更新链表

改造方案:
1. 在 sc_fifo 中添加 `std::mutex` (仅多线程模式启用时使用)
2. `nb_read()` / `nb_write()` 用 mutex 保护缓冲区操作
3. `request_update()` 改为 per-thread update list, 在屏障后合并

### 2.6 事件通知处理

| 通知类型 | 跨 color 行为 | 处理方式 |
|---------|-------------|---------|
| 即时通知 `event.notify()` | 跨 color 不安全 | 第一期: 检测并报错. 后续: 迭代重执行 |
| Delta 通知 `event.notify(SC_ZERO_TIME)` | 安全 | per-thread delta event list, 屏障后合并 |
| 定时通知 `event.notify(delay)` | 安全 | 主线程处理, 不受并行影响 |

---

## 3. 文件修改清单

### 3.1 内核核心 (必须修改)

| 文件 | 修改内容 |
|-----|---------|
| `sc_simcontext.h` | 添加 `m_max_threads`, `m_thread_pool`, 线程局部状态声明, `set_max_thread()` 声明 |
| `sc_simcontext.cpp` | 改造 `crunch()` 方法实现并行调度, 实现 `set_max_thread()`, 屏障同步 |
| `sc_simcontext_int.h` | `set_curr_proc()` / `reset_curr_proc()` 改为操作 thread_local, `pop_runnable_method()` 按 color 分区 |
| `sc_process.h` | 在 `sc_process_b` 添加 `m_color` 字段 |
| `sc_method_process.h` | `trigger_static()` 按 color 推入对应队列 |
| `sc_module.h` | 添加 `set_parallel_color()` / `get_parallel_color()` 方法, color 传播到子进程 |
| `sc_module.cpp` | 实现 color 设置和传播 |
| `sc_runnable.h` | 添加 per-color 队列结构, 分区方法声明 |
| `sc_runnable_int.h` | 实现 per-color push/pop/toggle |
| `sc_event.h` | 添加 per-thread delta event list 支持 |
| `sc_event.cpp` | `notify(SC_ZERO_TIME)` 推入当前线程的 delta list; `notify()` (即时) 跨 color 检测 |
| `sc_prim_channel.h` | `request_update()` 改为 per-thread update list |
| `sc_prim_channel.cpp` | 实现 per-thread update list 和合并逻辑 |

### 3.2 通信层 (需要修改)

| 文件 | 修改内容 |
|-----|---------|
| `sc_fifo.h` | 添加 `std::mutex`, `nb_read()` / `nb_write()` 加锁, `request_update()` 改用 per-thread |
| `sc_signal.h` | `write()` 的 `m_current_writer` 检查改为 thread_local |
| `sc_prim_channel.h` | per-thread update list 基础设施 |

### 3.3 新增文件

| 文件 | 内容 |
|-----|------|
| `sc_mt_thread_pool.h/cpp` | 线程池实现 (工作线程管理, 屏障同步) |
| `sc_mt_barrier.h` | 屏障同步原语 (基于 std::barrier 或 pthread_barrier) |
| `sc_mt_api.h` | 公共 API 头文件 (`set_max_thread`, `get_max_thread`) |

---

## 4. 实施阶段

### Phase A: 基础设施 (1-2天)

1. **添加 color 字段** — 在 `sc_process_b` 添加 `m_color`, 默认 -1
2. **添加 `set_parallel_color()` 到 sc_module** — 传播到模块的所有进程
3. **实现 `set_max_thread()` API** — 存储到 sc_simcontext
4. **创建线程池和屏障** — `sc_mt_thread_pool`, `sc_mt_barrier`
5. **测试**: 不改变调度行为, 验证 color 设置和 API 调用不影响原程序

### Phase B: 线程局部化 (1-2天)

1. **`m_curr_proc_info` 改为 thread_local** — 每线程独立
2. **`m_current_writer` 改为 thread_local**
3. **修改 `set_curr_proc()` / `reset_curr_proc()`** — 操作 thread_local
4. **修改所有访问 `m_curr_proc_info` 的路径** — 通过 thread_local 获取
5. **测试**: 单线程模式下验证行为不变

### Phase C: 并行调度 (2-3天)

1. **改造 `sc_runnable`** — per-color push/pop 队列
2. **改造 `crunch()`** — 分区 → 并行执行 → 屏障同步
3. **实现工作线程函数** — 从 per-color 队列 pop 并执行
4. **处理即时通知** — 第一期: 跨 color 即时通知检测并报错
5. **测试**: 多 color 测试, 验证并行执行正确性

### Phase D: 通道线程安全 (2-3天)

1. **sc_fifo 加锁** — mutex 保护 `nb_read()` / `nb_write()`
2. **per-thread update list** — 替代全局 update list
3. **sc_signal write check 线程安全化**
4. **Delta event per-thread list** — 屏障后合并
5. **测试**: 跨 color fifo 通信测试, 数据一致性验证

### Phase E: 集成测试和性能调优 (2-3天)

1. **运行 perf-testcase** — 对比单线程/多线程性能
2. **结果一致性验证** — 多线程前后结果相同
3. **可重复性验证** — 多次运行结果一致
4. **性能报告生成**
5. **边界情况处理** — 0 color module, 单 color, color 数 > 线程数

---

## 5. 测试方式

### 5.1 正确性测试

| 测试点 | 方法 | 预期 |
|-------|------|------|
| 修改前后结果一致 | 运行 perf-testcase, 对比输出 | token 计数完全一致 |
| 多次执行可重复 | 同一配置运行 10 次 | 每次结果相同 |
| 跨 color 通信 | color0 的 producer → fifo → color1 的 consumer | 数据无丢失, 顺序正确 |
| Delta cycle 一致 | 对比 delta_count | 单线程和多线程 delta_count 相同 |

### 5.2 性能测试

使用 `perf-testcase/` 中的测试程序:

```
# 单线程基准 (color=-1, max_thread=0)
./build/multi_chain_perf 4 4 1000 10000 16 10

# 多线程 (4 chains, 每个 chain 不同 color, max_thread=4)
./build/multi_chain_perf 4 4 1000 10000 16 10  # 需要在代码中设置 color
```

预期结果:
- 4 chain 4 stage: 单线程 ~0.31s → 多线程目标 < 0.15s (2x+ 加速)
- 4 chain 8 stage: 单线程 ~0.51s → 多线程目标 < 0.25s (2x+ 加速)

### 5.3 回归测试

- 运行 SystemC 自带的 examples (simple_fifo, simple_async 等)
- 确保不设置 color 时行为完全不变

---

## 6. 风险和限制

### 高风险
1. **sc_signal 的 write check** — `m_current_writer` 用于检测多写冲突, 改为 thread_local 后需要确保同一线程内的检查逻辑不变
2. **立即通知的跨 color 场景** — 如果用户代码在 color0 的方法中调用 `event.notify()`, 而 color1 的方法对该 event 敏感, 第一期会报错. 需要文档说明
3. **sc_fifo 性能** — mutex 开销可能抵消并行收益, 需要测试. 可考虑 lock-free 方案

### 中风险
1. **delta event 合并开销** — 每个 delta cycle 结束后需要合并 per-thread delta event list
2. **线程创建开销** — 线程池需要在 sc_start 时创建, sc_stop 时销毁
3. **color 分配策略** — 用户需要理解 color 分配规则, 错误的分配可能导致性能下降

### 已知限制 (第一期)
- 不支持 SC_THREAD 并行
- 不支持跨 color 即时通知
- 不支持动态 color 变更 (sc_start 后不可修改)
- color 数不能超过 max_thread

---

## 7. 用户使用示例

```cpp
#include <systemc>

SC_MODULE(MyModule) {
    sc_in<bool> clk;
    sc_fifo_in<uint32_t> in;
    sc_fifo_out<uint32_t> out;

    SC_CTOR(MyModule) {
        SC_METHOD(process);
        sensitive << clk.pos();
        dont_initialize();
    }

    void process() {
        uint32_t data;
        if (!in.nb_read(data)) return;
        heavy_work(10000);
        out.nb_write(data);
    }
};

int sc_main(int argc, char* argv[]) {
    set_max_thread(4);  // 启用 4 线程

    sc_clock clk("clk", 10, SC_NS);

    MyModule m0("m0"), m1("m1"), m2("m2"), m3("m3");
    sc_fifo<uint32_t> f0("f0", 16), f1("f1", 16), f2("f2", 16), f3("f3", 16);

    m0.clk(clk); m0.in(f0); m0.out(f1);
    m1.clk(clk); m1.in(f1); m1.out(f2);
    m2.clk(clk); m2.in(f2); m2.out(f3);
    m3.clk(clk); m3.in(f3); m3.out(f0);

    // 设置并行 color — 不同 chain 的同位置 module 同一 color
    m0.set_parallel_color(0);
    m1.set_parallel_color(1);
    m2.set_parallel_color(2);
    m3.set_parallel_color(3);

    sc_start();
    return 0;
}
```

---

## 8. 附录: Oracle 分析要点

### SystemC 2.3.2 内核架构
- 单一全局 `sc_simcontext`, 明确标注 "Not MT safe"
- Delta cycle 三阶段: EVALUATE → UPDATE → NOTIFICATION
- `crunch()` 方法是主调度循环, 顺序执行所有 runnable method
- `sc_runnable` 是链表队列, push/pop 双队列设计
- `sc_fifo` 使用 kernel event 的 `wait()` 实现阻塞, 非线程安全
- `sc_host_mutex` / `sc_host_semaphore` 可用于线程同步
- `async_request_update()` 是线程安全的

### 第三方研究参考
- SCale: 内存访问监控 + 回滚, 64核 34x 加速
- SCope: 时间解耦并行内核, 4核 4x 加速
- parSC: Delta cycle 同步并行
- RISC: 编译器静态冲突分析
- sc-during: 在未修改的 SystemC 上实现并行

### IEEE 1666-2023
- 允许并行实现, 但不要求
- "An implementation running on a machine that provides hardware support for concurrent processes may permit two or more processes to run concurrently"
