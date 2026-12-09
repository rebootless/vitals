#include "panels.h"
#include "format.h"

#include <functional>

namespace {

// each column is its header plus 6 spaces; higher `drop` leaves first when the panel is narrow
struct Column {
    const char* header;
    int         drop;
    std::function<std::string(const ProcInfo&)> text;
};

constexpr int GAP      = 6;
constexpr int NAME_MIN = 20;

std::string ellipsis(const std::string& s, int w) {
    if (str_cols(s) <= w) return s;
    return w > 3 ? str_trunc(s, w - 3) + "..." : str_trunc(s, w);
}

std::string one_decimal(double v) {
    char b[16];
    snprintf(b, sizeof(b), "%.1f", v);
    return b;
}

std::string cpu_time(ull s) {
    char b[24];
    snprintf(b, sizeof(b), "%llu:%02llu:%02llu", s / 3600, s / 60 % 60, s % 60);
    return b;
}

}

void panel_processes(ncplane* n, int y, int x, int h, int w) {
    auto [iy, ix, ih, iw] = draw_box(n, y, x, h, w, "Processes");
    if (ih <= 0 || iw <= 0) return;

    std::vector<Column> cols = {
        {"PID",     0, [](const ProcInfo& p) { return std::to_string(p.pid); }},
        {"User",    1, [](const ProcInfo& p) { return ellipsis(p.user, 9); }},
        {"S",       4, [](const ProcInfo& p) { return std::string(1, p.state); }},
        {"CPU%",    0, [](const ProcInfo& p) { return one_decimal(p.cpu_pct); }},
        {"MEM%",    2, [](const ProcInfo& p) {
            return one_decimal(G.mem.MemTotal ? 100.0 * static_cast<double>(p.rss_kib) / G.mem.MemTotal : 0.0); }},
        {"Memory",  0, [](const ProcInfo& p) { return fmt_mem_kib(p.rss_kib); }},
        {"Threads", 5, [](const ProcInfo& p) { return std::to_string(p.threads); }},
        {"Time",    3, [](const ProcInfo& p) { return cpu_time(p.time_s); }},
    };
    auto width = [](const Column& c) { return str_cols(c.header) + GAP; };

    for (int drop = 5; drop > 0; --drop) {
        int total = NAME_MIN;
        for (const Column& c : cols) total += width(c);
        if (total <= iw) break;
        cols.erase(std::remove_if(cols.begin(), cols.end(),
                                  [&](const Column& c) { return c.drop == drop; }), cols.end());
    }

    int cx = 0;
    auto cell = [&](int row, const std::string& s, int cw) {
        if (cx < iw) ncplane_putstr_yx(n, row, ix + cx, str_trunc(s, iw - cx).c_str());
        cx += cw;
    };
    // the command is last and takes whatever is left
    auto last = [&](int row, const std::string& s) {
        if (cx < iw) ncplane_putstr_yx(n, row, ix + cx, ellipsis(s, iw - cx).c_str());
    };

    nc_set(n, theme().LABEL);
    for (const Column& c : cols) cell(iy, c.header, width(c));
    last(iy, "Name");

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
        cx = 0;
        for (const Column& c : cols) {
            if (std::string_view(c.header) == "CPU%") nc_set(n, pct_color(std::min(100.0, p.cpu_pct)), NCSTYLE_BOLD);
            else nc_set(n, std::string_view(c.header) == "PID" ? theme().MUTED : theme().FG);
            cell(row, c.text(p), width(c));
        }
        nc_set(n, theme().FG);
        last(row, p.command);
        row++;
    }
}
