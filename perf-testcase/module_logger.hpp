#ifndef MODULE_LOGGER_HPP
#define MODULE_LOGGER_HPP

#include <systemc>
#include <fstream>
#include <string>
#include <vector>
#include <cstdint>
#include <sysc/communication/sc_host_mutex.h>

using namespace sc_core;

struct LogEntry {
    double sim_time_ns;
    uint64_t delta_count;
    std::string module_name;
    std::string action;
    uint32_t data_value;
    int seq_num;
};

class ModuleLogger {
public:
    static ModuleLogger& instance() {
        static ModuleLogger inst;
        return inst;
    }

    void enable() { m_enabled = true; }
    void disable() { m_enabled = false; }
    bool is_enabled() const { return m_enabled; }

    void log(const std::string& module_name, const std::string& action,
             uint32_t data_value, int seq_num) {
        if (!m_enabled) return;
        m_mutex.lock();
        LogEntry entry;
        entry.sim_time_ns = sc_time_stamp().to_seconds() * 1e9;
        entry.delta_count = sc_delta_count();
        entry.module_name = module_name;
        entry.action = action;
        entry.data_value = data_value;
        entry.seq_num = seq_num;
        m_entries.push_back(entry);
        m_mutex.unlock();
    }

    void clear() { m_entries.clear(); }

    const std::vector<LogEntry>& entries() const { return m_entries; }

    bool save_to_file(const std::string& filename) const {
        std::ofstream ofs(filename);
        if (!ofs.is_open()) return false;
        ofs << "sim_time_ns,delta_count,module_name,action,data_value,seq_num\n";
        for (const auto& e : m_entries) {
            ofs << e.sim_time_ns << ","
                << e.delta_count << ","
                << e.module_name << ","
                << e.action << ","
                << e.data_value << ","
                << e.seq_num << "\n";
        }
        ofs.close();
        return true;
    }

    static bool compare_files(const std::string& file1, const std::string& file2,
                              std::string& diff_report) {
        std::ifstream f1(file1), f2(file2);
        if (!f1.is_open() || !f2.is_open()) {
            diff_report = "Cannot open one or both files";
            return false;
        }

        std::vector<std::string> lines1, lines2;
        std::string line;
        while (std::getline(f1, line)) lines1.push_back(line);
        while (std::getline(f2, line)) lines2.push_back(line);
        f1.close();
        f2.close();

        if (lines1.size() != lines2.size()) {
            diff_report = "Line count mismatch: file1=" + std::to_string(lines1.size()) +
                         " file2=" + std::to_string(lines2.size());
            return false;
        }

        int mismatches = 0;
        for (size_t i = 1; i < lines1.size(); i++) {
            if (lines1[i] != lines2[i]) {
                if (mismatches < 20) {
                    diff_report += "Line " + std::to_string(i) + ":\n  seq: " + lines1[i] + "\n  par: " + lines2[i] + "\n\n";
                }
                mismatches++;
            }
        }

        if (mismatches > 0) {
            diff_report = "Total mismatches: " + std::to_string(mismatches) + "\n" + diff_report;
            return false;
        }

        diff_report = "All " + std::to_string(lines1.size() - 1) + " entries match perfectly";
        return true;
    }

private:
    ModuleLogger() : m_enabled(false) {}
    bool m_enabled;
    std::vector<LogEntry> m_entries;
    sc_core::sc_host_mutex m_mutex;
};

#define MT_LOG(action, data, seq) \
    ModuleLogger::instance().log(name(), action, data, seq)

#endif // MODULE_LOGGER_HPP
