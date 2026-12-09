#include "procs.h"

#include <algorithm>
#include <cctype>
#include <dirent.h>
#include <fstream>
#include <iterator>
#include <pwd.h>
#include <sstream>
#include <sys/stat.h>

bool parse_proc_stat_from(std::istream& in, ProcStat& p) {
    std::string line;
    std::getline(in, line, '\0'); // the name may hold spaces, ')' and newlines
    const size_t open = line.find('('), close = line.rfind(')');
    if (open == std::string::npos || close == std::string::npos || close < open) return false;

    p.pid  = std::atoi(line.c_str());
    p.name = line.substr(open + 1, close - open - 1);
    for (char& c : p.name)
        if (std::iscntrl(static_cast<unsigned char>(c))) c = '?';

    std::istringstream ss(line.substr(close + 1));
    std::string tok;
    ull utime = 0, stime = 0;
    for (int field = 3; field <= 24 && ss >> tok; ++field) {
        const ull v = std::strtoull(tok.c_str(), nullptr, 10);
        if      (field == 3)  p.state     = tok[0];
        else if (field == 20) p.threads   = static_cast<int>(v);
        else if (field == 14) utime       = v;
        else if (field == 15) stime       = v;
        else if (field == 22) p.start     = v;
        else if (field == 24) { p.rss_pages = v; p.ticks = utime + stime; return true; }
    }
    return false;
}

std::string command_from(std::istream& in, const std::string& name) {
    std::string cmd((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    while (!cmd.empty() && cmd.back() == '\0') cmd.pop_back();
    if (cmd.empty()) return "[" + name + "]";
    for (char& c : cmd)
        if (c == '\0' || std::iscntrl(static_cast<unsigned char>(c))) c = ' ';
    return cmd;
}

void fill_details(std::vector<ProcInfo>& procs) {
    static std::map<uid_t, std::string> users;
    for (ProcInfo& p : procs) {
        const std::string dir = "/proc/" + std::to_string(p.pid);

        std::ifstream f(dir + "/cmdline");
        if (f) p.command = command_from(f, p.name);

        struct stat st{};
        if (::stat(dir.c_str(), &st) != 0) continue;
        auto it = users.find(st.st_uid);
        if (it == users.end()) {
            const passwd* pw = getpwuid(st.st_uid);
            it = users.emplace(st.st_uid, pw ? pw->pw_name : std::to_string(st.st_uid)).first;
        }
        p.user = it->second;
    }
}

ProcMap read_procs() {
    ProcMap result;
    DIR* dir = opendir("/proc");
    if (!dir) return result;
    while (const dirent* e = readdir(dir)) {
        if (!std::isdigit(static_cast<unsigned char>(e->d_name[0]))) continue;
        std::ifstream f(std::string("/proc/") + e->d_name + "/stat");
        ProcStat p;
        if (f && parse_proc_stat_from(f, p)) result[p.pid] = std::move(p);
    }
    closedir(dir);
    return result;
}

std::vector<ProcInfo> top_procs(const ProcMap& prev, const ProcMap& cur, double dt, long hz, long page_kib) {
    std::vector<ProcInfo> all;
    all.reserve(cur.size());
    for (const auto& [pid, p] : cur) {
        double pct = 0.0;
        const auto it = prev.find(pid);
        // a different start time means the PID was reused
        if (it != prev.end() && it->second.start == p.start && p.ticks >= it->second.ticks && dt > 0 && hz > 0)
            pct = 100.0 * static_cast<double>(p.ticks - it->second.ticks) / (dt * static_cast<double>(hz));
        all.push_back({pid, p.name, pct, p.rss_pages * static_cast<ull>(page_kib), p.state, p.threads,
                       hz > 0 ? p.ticks / static_cast<ull>(hz) : 0, "", p.name});
    }
    const size_t keep = std::min(all.size(), static_cast<size_t>(PROC_MAX));
    std::partial_sort(all.begin(), all.begin() + static_cast<long>(keep), all.end(),
                      [](const ProcInfo& a, const ProcInfo& b) {
                          return a.cpu_pct != b.cpu_pct ? a.cpu_pct > b.cpu_pct : a.rss_kib > b.rss_kib;
                      });
    all.resize(keep);
    return all;
}
