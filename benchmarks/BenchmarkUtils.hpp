#pragma once

#include <vector>
#include <chrono>
#include <algorithm>
#include <numeric>
#include <string>
#include <iostream>
#include <sstream>
#include <map>

namespace scheduler {
namespace benchmark {

struct LatencyStats {
    double p50_us{0.0};
    double p95_us{0.0};
    double p99_us{0.0};
    double mean_us{0.0};
};

// Computes percentiles and mean from raw durations in microseconds
inline LatencyStats computeLatencyStats(std::vector<double>& lat_us) {
    LatencyStats stats;
    if (lat_us.empty()) return stats;

    std::sort(lat_us.begin(), lat_us.end());
    size_t size = lat_us.size();

    stats.p50_us = lat_us[size * 0.50];
    stats.p95_us = lat_us[size * 0.95];
    stats.p99_us = lat_us[size * 0.99];

    double sum = std::accumulate(lat_us.begin(), lat_us.end(), 0.0);
    stats.mean_us = sum / size;

    return stats;
}

class CommandLineParser {
public:
    CommandLineParser(int argc, char* argv[]) {
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg.rfind("--", 0) == 0) {
                size_t pos = arg.find('=');
                if (pos != std::string::npos) {
                    std::string key = arg.substr(2, pos - 2);
                    std::string value = arg.substr(pos + 1);
                    args_[key] = value;
                } else if (i + 1 < argc) {
                    std::string key = arg.substr(2);
                    std::string value = argv[++i];
                    args_[key] = value;
                }
            } else {
                positional_.push_back(arg);
            }
        }
    }

    bool has(const std::string& key) const {
        return args_.find(key) != args_.end();
    }

    std::string get(const std::string& key, const std::string& default_val = "") const {
        auto it = args_.find(key);
        if (it != args_.end()) {
            return it->second;
        }
        return default_val;
    }

    int getInt(const std::string& key, int default_val) const {
        if (!has(key)) return default_val;
        return std::stoi(get(key));
    }

    double getDouble(const std::string& key, double default_val) const {
        if (!has(key)) return default_val;
        return std::stod(get(key));
    }

    std::vector<int> getIntList(const std::string& key, const std::vector<int>& default_val) const {
        if (!has(key)) return default_val;
        std::vector<int> vals;
        std::stringstream ss(get(key));
        std::string item;
        while (std::getline(ss, item, ',')) {
            vals.push_back(std::stoi(item));
        }
        return vals;
    }

    const std::vector<std::string>& getPositional() const {
        return positional_;
    }

private:
    std::map<std::string, std::string> args_;
    std::vector<std::string> positional_;
};

inline void printCSVRow(const std::string& benchmark, size_t workers, size_t tasks, 
                         double runtime_ms, double throughput, const LatencyStats& stats) {
    std::cout << benchmark << ","
              << workers << ","
              << tasks << ","
              << runtime_ms << ","
              << throughput << ","
              << stats.p50_us << ","
              << stats.p95_us << ","
              << stats.p99_us << std::endl;
}

} // namespace benchmark
} // namespace scheduler
