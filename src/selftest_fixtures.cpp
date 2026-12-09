#include "selftest_fixtures.h"

#include "format.h"
#include "gpu.h"
#include "procfs.h"
#include "procs.h"
#include "sysinfo.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <unistd.h>
#include <sstream>
#include <string>
#include <sys/utsname.h>

namespace {

struct utsname fake_utsname() {
    struct utsname u{};
    std::snprintf(u.sysname,  sizeof(u.sysname),  "Linux");
    std::snprintf(u.nodename, sizeof(u.nodename), "myhost");
    std::snprintf(u.release,  sizeof(u.release),  "6.1.0-generic");
    std::snprintf(u.version,  sizeof(u.version),  "#1 SMP");
    std::snprintf(u.machine,  sizeof(u.machine),  "x86_64");
    return u;
}

}

Result check_fixture_cpu() {
    std::istringstream before("cpu  0 0 0 0 0 0 0 0 0 0\n");
    std::istringstream after ("cpu  50 0 0 50 0 0 0 0 0 0\n");
    const cpustat c0 = parse_cpustat_from(before);
    const cpustat c1 = parse_cpustat_from(after);

    const double pct = cpu_delta(c0, c1);
    // total 0->100 (dt=100), idle 0->50 (di=50) => 100*(1-50/100) = 50%
    if (std::abs(pct - 50.0) > 0.01)
        return fail("cpu_delta: expected 50.0, got " + std::to_string(pct));
    return ok();
}

Result check_fixture_memory() {
    std::istringstream in(
        "MemTotal:       10000000 kB\n"
        "MemFree:         2000000 kB\n"
        "MemAvailable:    5000000 kB\n"
        "Buffers:          100000 kB\n"
        "Cached:          3000000 kB\n"
        "SwapTotal:       2000000 kB\n"
        "SwapFree:        2000000 kB\n"
        "Slab:             200000 kB\n"
        "Shmem:            100000 kB\n"
        "SReclaimable:     100000 kB\n");
    const meminfo mi = parse_meminfo_from(in);

    if (mi.MemTotal != 10000000) return fail("MemTotal parsed wrong");
    if (mi.MemFree  != 2000000)  return fail("MemFree parsed wrong");

    const MemUsed mu = mem_used(mi);
    // reclaimable = 100000+3000000+100000 = 3200000
    // used = 10000000 - 2000000 - 3200000 = 4800000 kiB => 48%
    if (mu.used_kib != 4800000)
        return fail("mem_used: expected 4800000 KiB, got " + std::to_string(mu.used_kib));
    if (std::abs(mu.pct - 48.0) > 0.01)
        return fail("mem_used: expected 48.0%, got " + std::to_string(mu.pct));
    return ok();
}

Result check_fixture_pressure() {
    std::istringstream in("some avg10=1.50 avg60=0.80 avg300=0.20 total=12345\n"
                          "full avg10=9.00 avg60=0.00 avg300=0.00 total=0\n");
    const double v = parse_pressure_from(in);
    if (std::abs(v - 1.5) > 0.001)
        return fail("parse_pressure_from: expected 1.5, got " + std::to_string(v));
    return ok();
}

Result check_fixture_gpu() {
    // 0x1002 is AMD's PCI vendor ID
    const GpuVendor v = gpu_vendor_from_id("0x1002");
    if (v != GpuVendor::AMD)
        return fail("gpu_vendor_from_id(\"0x1002\"): expected AMD");
    if (gpu_rank(GpuVendor::Nvidia, "0000:01:00.0", -1) <= gpu_rank(GpuVendor::Intel, "0000:00:02.0", -1))
        return fail("gpu_rank: discrete card must outrank the iGPU");
    return ok();
}

static bool mounts_ok() {
    std::istringstream in("/dev/sda2 / ext4 rw 0 0\n"
                          "/dev/sda1 /boot/efi vfat rw 0 0\n"
                          "tmpfs /run tmpfs rw 0 0\n"
                          "/dev/sdb1 /srv/my\\040data ext4 rw 0 0\n"
                          "/dev/sdb1 /mnt/bind ext4 rw 0 0\n"
                          "nas:/x /mnt/nfs nfs4 rw 0 0\n"
                          "tank /tank zfs rw 0 0\n");
    return mount_points_from(in) == std::vector<std::string>{"/srv/my data", "/tank"};
}

Result check_fixture_storage() {
    auto sample = [](unsigned long long rd_sectors, unsigned long long wr_sectors) {
        std::ostringstream ss;
        ss << "   8       0 sda 100 0 " << rd_sectors << " 10 200 0 " << wr_sectors << " 20 0 30\n";
        return ss.str();
    };
    std::istringstream before(sample(2000, 4000));
    std::istringstream after (sample(2200, 4500));
    const auto disks0 = parse_diskstats_from(before);
    const auto disks1 = parse_diskstats_from(after);
    if (disks0.size() != 1 || disks0[0].device != "sda")
        return fail("parse_diskstats_from: expected one \"sda\" entry");

    const DiskRate r = disk_rate(disks0[0].sectors_read,    disks1[0].sectors_read,
                                 disks0[0].sectors_written, disks1[0].sectors_written, 2.0);
    // (2200-2000)*512/2 = 51200 B/s ; (4500-4000)*512/2 = 128000 B/s
    if (std::abs(r.read_bytes_per_sec - 51200.0) > 0.01)
        return fail("disk_rate(read): expected 51200 B/s, got " + std::to_string(r.read_bytes_per_sec));
    if (std::abs(r.write_bytes_per_sec - 128000.0) > 0.01)
        return fail("disk_rate(write): expected 128000 B/s, got " + std::to_string(r.write_bytes_per_sec));

    // Total: whole disks only; partitions and virtual devices must not be counted twice
    std::istringstream mixed(
        "   8       0 sda 100 0 2000 10 200 0 4000 20 0 30\n"
        "   8       1 sda1 90 0 1800 10 180 0 3600 20 0 30\n"
        " 259       0 nvme0n1 100 0 1000 10 200 0 3000 20 0 30\n"
        " 259       1 nvme0n1p1 90 0 900 10 180 0 2900 20 0 30\n"
        " 253       0 dm-0 50 0 500 5 50 0 500 5 0 10\n"
        "   7       0 loop0 10 0 100 1 0 0 0 0 0 1\n");
    const DiskTotals t = disk_totals(parse_diskstats_from(mixed));
    // read (2000+1000)*512 = 1536000 B ; write (4000+3000)*512 = 3584000 B
    if (!t.any)
        return fail("disk_totals: expected whole disks to be found");
    if (t.read_bytes != 1536000ULL)
        return fail("disk_totals(read): expected 1536000 B, got " + std::to_string(t.read_bytes));
    if (t.write_bytes != 3584000ULL)
        return fail("disk_totals(write): expected 3584000 B, got " + std::to_string(t.write_bytes));
    diskstats a{}, b{};
    b.reads_completed = 30; b.writes_completed = 20; b.read_time_ms = 100; b.write_time_ms = 150; b.io_time_ms = 500;
    const DiskLoad l = disk_load(a, b, 2.0);
    if (std::abs(l.busy_pct - 25.0) > 0.01 || std::abs(l.await_ms - 5.0) > 0.01)
        return fail("disk_load: expected 25% busy and 5 ms await");
    if (parent_of("xvda1") != "xvda" || !parent_of("xvda").empty())
        return fail("parent_of: xvda1 must be a partition of xvda");
    if (!mounts_ok()) return fail("mount_points_from: wrong mount list");
    return ok();
}

Result check_fixture_network() {
    auto sample = [](unsigned long long rx, unsigned long long tx) {
        std::ostringstream ss;
        ss << "Inter-|   Receive                                                |  Transmit\n"
           << " face |bytes    packets errs drop fifo frame compressed multicast|bytes    packets errs drop fifo colls carrier compressed\n"
           << "  eth0: " << rx << " 10 0 0 0 0 0 0 " << tx << " 20 0 0 0 0 0 0\n";
        return ss.str();
    };
    std::istringstream before(sample(1000, 2000));
    std::istringstream after (sample(1500, 2800));
    const auto nets0 = parse_netdev_from(before);
    const auto nets1 = parse_netdev_from(after);
    if (nets0.size() != 1 || nets0[0].interface != "eth0")
        return fail("parse_netdev_from: expected one \"eth0\" entry");

    const double rx_rate = net_rate_bytes(nets0[0].rx_bytes, nets1[0].rx_bytes, 2.0);
    const double tx_rate = net_rate_bytes(nets0[0].tx_bytes, nets1[0].tx_bytes, 2.0);
    if (std::abs(rx_rate - 250.0) > 0.01)
        return fail("net_rate_bytes(rx): expected 250 B/s, got " + std::to_string(rx_rate));
    if (std::abs(tx_rate - 400.0) > 0.01)
        return fail("net_rate_bytes(tx): expected 400 B/s, got " + std::to_string(tx_rate));
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path root = fs::temp_directory_path(ec) / ("vitals-link-" + std::to_string(getpid()));
    fs::create_directories(root / "eth0", ec);
    std::ofstream(root / "eth0" / "speed") << "2500\n";
    const int speed = link_speed("eth0", root.string()), none = link_speed("wlan0", root.string());
    fs::remove_all(root, ec);
    if (speed != 2500 || none != -1) return fail("link_speed: expected 2500 and -1");
    if (fmt_link(100) != "100M" || fmt_link(2500) != "2.5G" || fmt_link(-1) != "-")
        return fail("fmt_link: wrong text");
    std::vector<netdev> both(2);
    both[0].interface = "eth0";
    both[1].interface = "wg0";
    if (counts_in_totals("wg0", both) || !counts_in_totals("eth0", both))
        return fail("counts_in_totals: a tunnel must not be summed with its carrier");
    if (fmt_net_rate(62500) != "500.0 Kbps" || fmt_bytes(1ULL << 40) != "1.00 TiB")
        return fail("formatting: expected Kbps and TiB");
    return ok();
}

Result check_fixture_thermal() {
    const double c = millideg_to_celsius(45000);
    if (std::abs(c - 45.0) > 0.001)
        return fail("millideg_to_celsius(45000): expected 45.0, got " + std::to_string(c));
    return ok();
}

Result check_fixture_fans() {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path root = fs::temp_directory_path(ec) / ("vitals-selftest-fans-" + std::to_string(::getpid()));
    if (ec) return skip("no temporary directory");
    fs::remove_all(root, ec);

    auto put = [&](const char* dir, const char* file, const char* text) {
        fs::create_directories(root / dir);
        std::ofstream(root / dir / file) << text << "\n";
    };
    put("hwmon0", "name", "nct6687");
    put("hwmon0", "fan1_input", "698");
    put("hwmon0", "fan2_input", "0");
    put("hwmon0", "fan10_input", "5");          // fan10 and above are never listed
    put("hwmon1", "name", "it8688");
    put("hwmon1", "fan1_input", "1200");
    put("hwmon1", "fan1_label", "CPU_FAN");
    put("hwmon1", "fan2_input", "900");
    put("hwmon1", "fan2_label", "CPU_OPT");      // a repeated name falls back to the first free FAN<n>

    GpuInfo g;
    g.fan_pct = 45.0;
    const std::vector<FanInfo> fans = collect_fans({g}, root.string());
    fs::remove_all(root, ec);

    // GPU first, then the board's channels in order
    const char* names[] = {"GPU", "FAN1", "FAN2", "CPU", "FAN3"};
    const int   rpms[]  = {-1, 698, 0, 1200, 900};
    if (fans.size() != 5)
        return fail("collect_fans: expected 5 fans, got " + std::to_string(fans.size()));
    for (size_t i = 0; i < 5; ++i) {
        if (fans[i].name != names[i] || fans[i].rpm != rpms[i])
            return fail("collect_fans: entry " + std::to_string(i) + " expected " + names[i] + ", got " + fans[i].name);
    }
    if (fans[0].pct != 45) return fail("collect_fans: GPU fan expected 45 %");
    return ok();
}

Result check_fixture_hostname() {
    const systemuname s = systemuname_from(fake_utsname());
    if (s.hostname != "myhost")
        return fail("systemuname_from: expected hostname \"myhost\", got \"" + s.hostname + "\"");
    return ok();
}

Result check_fixture_kernel() {
    const systemuname s = systemuname_from(fake_utsname());
    if (s.kernel_release != "6.1.0-generic")
        return fail("systemuname_from: expected kernel_release \"6.1.0-generic\", got \"" + s.kernel_release + "\"");
    return ok();
}

Result check_fixture_loadavg() {
    std::istringstream in("0.50 0.30 0.10 2/300 1234\n");
    const loadavg l = parse_loadavg_from(in);
    if (std::abs(l.load1 - 0.50) > 0.001 || std::abs(l.load5 - 0.30) > 0.001 ||
        std::abs(l.load15 - 0.10) > 0.001)
        return fail("parse_loadavg_from: load1/5/15 parsed wrong");
    if (l.running_tasks != 2 || l.total_tasks != 300)
        return fail("parse_loadavg_from: running/total tasks parsed wrong");
    if (l.last_pid != 1234)
        return fail("parse_loadavg_from: last_pid parsed wrong");
    return ok();
}

Result check_fixture_uptime() {
    std::istringstream in("12345.67 8000.00\n");
    const uptime u = parse_uptime_from(in);
    if (std::abs(u.uptime_seconds - 12345.67) > 0.001)
        return fail("parse_uptime_from: uptime_seconds parsed wrong");
    if (std::abs(u.idle_seconds - 8000.00) > 0.001)
        return fail("parse_uptime_from: idle_seconds parsed wrong");
    return ok();
}

Result check_fixture_processes() {
    auto parse = [](const char* ticks) {
        std::istringstream in(std::string("42 (a) b) S 1 1 1 0 -1 0 0 0 0 0 ") + ticks + " 0 0 20 0 1 0 777 1000 256\n");
        ProcStat p;
        parse_proc_stat_from(in, p);
        return ProcMap{{p.pid, p}};
    };
    const auto top = top_procs(parse("100 0"), parse("150 50"), 2.0, 100, 4);
    if (top.size() != 1 || top[0].name != "a) b" || top[0].rss_kib != 1024)
        return fail("parse_proc_stat_from: wrong name or rss");
    if (top[0].state != 'S' || top[0].threads != 1)
        return fail("parse_proc_stat_from: wrong state or threads");
    std::istringstream cmdline(std::string("python3\0app.py\0", 15)), empty;
    if (command_from(cmdline, "python3") != "python3 app.py" || command_from(empty, "kworker") != "[kworker]")
        return fail("command_from: wrong command line");
    if (std::abs(top[0].cpu_pct - 50.0) > 0.01)
        return fail("top_procs: expected 50%, got " + std::to_string(top[0].cpu_pct));
    return ok();
}
