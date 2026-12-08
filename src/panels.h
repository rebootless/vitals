#pragma once

#include "draw.h"
#include "sysinfo.h"
#include "gpu.h"

// bytes/s of one interface or device; 0 when it has no entry
inline double rate_of(const std::map<std::string, double>& rates, const std::string& name) {
    const auto it = rates.find(name);
    return it != rates.end() ? it->second : 0.0;
}

void panel_cpu    (ncplane* n, int y, int x, int h, int w,
                   double                      pct,
                   const std::vector<cpufreq>& freqs,
                   const std::vector<double>&  core_pcts);

void panel_memory (ncplane* n, int y, int x, int h, int w);

void panel_network(ncplane* n, int y, int x, int h, int w,
                   const std::vector<netdev>&        cur_net,
                   const std::map<std::string, double>& rx_rates,
                   const std::map<std::string, double>& tx_rates);

void panel_storage(ncplane* n, int y, int x, int h, int w,
                   const std::vector<diskstats>&        cur_disk,
                   const std::map<std::string, double>& rd_rates,
                   const std::map<std::string, double>& wr_rates);

// box height that shows everything the panel has
int network_height(const std::vector<netdev>& net);
int storage_height(const std::vector<diskstats>& disks);

void panel_thermal(ncplane* n, int y, int x, int h, int w,
                   const std::vector<thermal>&   zones,
                   const std::vector<HwmonChip>& hwmon,
                   const std::vector<GpuInfo>&   gpus);

void panel_fan    (ncplane* n, int y, int x, int h, int w);

void panel_processes(ncplane* n, int y, int x, int h, int w);

void panel_gpu    (ncplane* n, int y, int x, int h, int w,
                   const std::vector<GpuInfo>& gpus);

void panel_settings(ncplane* n, int rows, int cols);
