# 目标
我们的大部分SystemC的建模是基于式中clock建模的，但是systemc似乎没有提供多线程加速的版本，所以提速困难，因此想将原本的systemc改造成支持sc_module多线程的版本，并尽量减少对用户编码的影响

# 工作流
1. @Oracle 调用 @explore 先检查下systemc2.3.2的代码确认下systemc是否有多线程的能力, @librarian 检查最新版本的systemc是否有多线程的能力

2. 生成多个sc_module的systemc建模测试程序，要求所以module都是时钟驱动的，且互相之间用sc_fifo连接(可以有多个)，每个module之间，每个时钟驱动的method只有一个要求，执行事件尽可能长，写入到perf-testcase里，并添加运行速度统计

3. 查看[初始构想](#初始构想) 判断当前构想是否可行

4. 如果可行先列出详细构建计划和测试方式，并写入到`plan.md`

# 初始构想
1. 创建全局API函数`set_max_thread(int32_t max_threads)`用于设置systemc最大可分配的线程，执行sc_start之前均可以调用

2. SystemC最小单元为sc_module, 用户拓展的sc_module, 为sc_module添加`void set_parallel_color(int tid_color)`接口， 在初始化后，sc_start前，用户调用此接口设置每个module的color

3. 在sc_start开始前，基于层次关系和color分配多线程并行执行多个sc_module的method

# 测试点
1. 修改多线程前后，测试用例的执行结果需要相同

2. 多线程用例，多次调用后每次执行结果要可重复

3. 启用多线程后，仿真速度需要提升，并输出测试速度提升报告


# 其他
- 每次修改都需要提交git
- 测试时systemc不要安装到系统库，安装到perf-testcase目录下，且安装目录需要加入到.gitignore里


