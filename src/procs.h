#pragma once

#include "common.h"

#include <istream>
#include <map>
#include <string>
#include <vector>

struct ProcStat {
    int         pid = 0;
    std::string name;
    ull         ticks = 0, start = 0, rss_pages = 0;
};

// cpu_pct is per core, as in htop: 200% = two cores busy
struct ProcInfo {
    int         pid;
    std::string name;
    double      cpu_pct;
    ull         rss_kib;
};

constexpr int PROC_TOP = 5;   // rows the panel always asks for
constexpr int PROC_MAX = 128; // kept for when it grows

using ProcMap = std::map<int, ProcStat>;

bool                  parse_proc_stat_from(std::istream& in, ProcStat& p);
ProcMap               read_procs();
std::vector<ProcInfo> top_procs(const ProcMap& prev, const ProcMap& cur, double dt, long hz, long page_kib);
