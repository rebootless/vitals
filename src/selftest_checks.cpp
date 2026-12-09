#include "procs.h"
#include <unistd.h>
#include "selftest_checks.h"

#include "gpu.h"
#include "procfs.h"
#include "sysinfo.h"

#include <chrono>
#include <thread>
#include <vector>

Result check_cpu() {
    const cpustat before = parse_cpustat();
    if (parse_percpu().empty()) return fail("no per-core lines in /proc/stat");
    (void)parse_cpuinfo(); // the model name may legitimately be empty (e.g. ARM)

    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    const double pct = cpu_delta(before, parse_cpustat());
    if (!(pct >= 0.0 && pct <= 100.0)) return fail("CPU usage out of range");
    return ok();
}

Result check_memory() {
    const meminfo mi = parse_meminfo();
    if (mi.MemTotal == 0)           return fail("MemTotal is 0");
    if (mi.MemFree > mi.MemTotal)   return fail("MemFree exceeds MemTotal");
    if (mi.SwapFree > mi.SwapTotal) return fail("SwapFree exceeds SwapTotal");
    return ok();
}

Result check_gpu() {
    const std::vector<GpuInfo> gpus = parse_gpus();
    if (gpus.empty())              return skip("no GPU detected");
    if (gpus.front().name.empty()) return fail("GPU detected without a name");
    return ok();
}

Result check_storage() {
    const std::vector<diskstats> disks = parse_diskstats();
    if (disks.empty()) return fail("no devices in /proc/diskstats");
    if (!disk_totals(disks).any) return fail("no whole physical disks for Total");
    if (parse_filesystemstat("/").total_bytes == 0)
        return fail("root filesystem reports zero size");
    for (const Mount& m : collect_mounts())
        if (m.fs.used_bytes > m.fs.total_bytes) return fail("mount " + m.path + ": used exceeds total");
    for (const diskstats& d : disks) {
        const DiskLoad l = disk_load(diskstats{}, d, 1.0);
        if (l.busy_pct < 0.0 || l.busy_pct > 100.0 || l.await_ms < 0.0)
            return fail("disk_load out of range for " + d.device);
    }
    return ok();
}

Result check_network() {
    const std::vector<netdev> nets = parse_netdev();
    if (nets.empty()) return fail("no interfaces in /proc/net/dev");
    (void)parse_snmp();
    for (const netdev& nd : nets) {
        const int speed = link_speed(nd.interface);
        if (speed != -1 && speed <= 0) return fail("link_speed out of range for " + nd.interface);
    }
    for (const netdev& nd : nets)
        if (!is_hidden_iface(nd.interface)) return ok();
    return skip("no non-virtual network interfaces");
}

Result check_pressure() {
    const pressure p = parse_pressure();
    if (p.cpu < 0 && p.memory < 0 && p.io < 0) return skip("kernel has no PSI");
    for (double v : {p.cpu, p.memory, p.io})
        if (v > 100.0) return fail("pressure above 100%");
    return ok();
}

Result check_thermal() {
    const bool zones = !parse_thermal().empty();
    const bool hwmon = !parse_hwmon().empty();
    if (!zones && !hwmon) return skip("no thermal zones or hwmon sensors");
    return ok();
}

Result check_fans() {
    const std::vector<FanInfo> fans = collect_fans(parse_gpus());
    if (fans.empty()) return skip("no fan channels in hwmon and no GPU fan reading");
    if (fans.size() > static_cast<size_t>(FAN_MAX)) return fail("more fans than FAN_MAX");
    for (size_t i = 0; i < fans.size(); ++i) {
        if (fans[i].rpm < 0 && fans[i].pct < 0) return fail("fan " + fans[i].name + " has neither RPM nor percent");
        for (size_t j = 0; j < i; ++j)
            if (fans[j].name == fans[i].name) return fail("duplicate fan name " + fans[i].name);
    }
    return ok();
}

Result check_processes() {
    const ProcMap procs = read_procs();
    if (procs.empty()) return fail("no readable /proc/PID/stat");
    const auto self = procs.find(static_cast<int>(getpid()));
    if (self == procs.end()) return fail("own PID is missing");
    std::vector<ProcInfo> one = top_procs({}, {*self}, 1.0, 100, 4);
    fill_details(one);
    if (one.empty() || one[0].user.empty() || one[0].command.empty())
        return fail("no user or command line for own PID");
    return ok();
}

Result check_hostname() {
    (void)parse_systemuname();
    return ok();
}

Result check_kernel() {
    if (parse_systemuname().kernel_release.empty())
        return fail("kernel_release is empty");
    return ok();
}

Result check_loadavg() {
    const loadavg l = parse_loadavg();
    if (l.total_tasks > 0 && l.running_tasks > l.total_tasks)
        return fail("running_tasks exceeds total_tasks");
    return ok();
}

Result check_uptime() {
    if (parse_uptime().uptime_seconds <= 0.0) return fail("uptime is not positive");
    return ok();
}
