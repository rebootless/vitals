#include "panels.h"
#include "format.h"

void panel_processes(ncplane* n, int y, int x, int h, int w) {
    auto [iy, ix, ih, iw] = draw_box(n, y, x, h, w, "Processes");
    if (ih <= 0 || iw <= 0) return;

    // PID, CPU and Memory are fixed, the name takes the rest
    const int name_w = std::max(4, std::min(32, iw - 8 - 8 - 12));

    nc_set(n, theme().LABEL);
    ncplane_printf_yx(n, iy, ix, "%-8s%-*s%8s%12s", "PID", name_w, "Name", "CPU", "Memory");

    if (G.procs.empty()) {
        if (ih > 1) {
            nc_set(n, theme().BORDER);
            ncplane_putstr_yx(n, iy + 1, ix, "N/A");
        }
        return;
    }

    int row = iy + 1;
    for (const ProcInfo& p : G.procs) {
        if (row >= iy + ih) break;
        nc_set(n, theme().MUTED);
        ncplane_printf_yx(n, row, ix, "%-8d", p.pid);
        nc_set(n, theme().FG);
        ncplane_printf_yx(n, row, ix + 8, "%-*s", name_w, str_trunc(p.name, name_w - 1).c_str());
        nc_set(n, pct_color(std::min(100.0, p.cpu_pct)), NCSTYLE_BOLD);
        ncplane_printf_yx(n, row, ix + 8 + name_w, "%7.1f%%", p.cpu_pct);
        nc_set(n, theme().FG);
        ncplane_printf_yx(n, row, ix + 16 + name_w, "%12s", fmt_mem_kib(p.rss_kib).c_str());
        row++;
    }
}
