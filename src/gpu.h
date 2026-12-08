#pragma once

#include <string>
#include <vector>

enum class GpuVendor { AMD, Intel, Nvidia, Unknown };

// -1.0 means "not available" (panel renders N/A)
struct GpuInfo {
    GpuVendor   vendor = GpuVendor::Unknown;
    std::string name;

    double util_pct    = -1.0;
    double mem_used_mb  = -1.0;
    double mem_total_mb = -1.0;
    double temp_c        = -1.0;
    double power_w        = -1.0;
    double fan_pct        = -1.0; // NVIDIA only: percent of max speed, not RPM
};

// higher wins: discrete cards over integrated ones
int gpu_rank(GpuVendor vendor, const std::string& pci_addr, double vram_bytes);

GpuVendor gpu_vendor_from_id(const std::string& vendor_id);

// at most one entry: the lowest-numbered /sys/class/drm/cardN
std::vector<GpuInfo> parse_gpus();
