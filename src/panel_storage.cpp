#include "panels.h"

int storage_height(const std::vector<diskstats>& disks) {
    int devices = 0;
    for (const auto& ds : disks) {
        if (is_virtual_disk(ds.device)) continue;
        const std::string parent = parent_of(ds.device);
        if (parent.empty() || std::any_of(disks.begin(), disks.end(),
                [&](const diskstats& d) { return d.device == parent; }))
            ++devices;
    }
    // box, history, Root, device header, Total and separators
    return 11 + static_cast<int>(G.mounts.size()) + std::max(1, devices);
}

void panel_storage(ncplane* n, int y, int x, int h, int w,
                   const std::vector<diskstats>& cur_disk,
                   const std::map<std::string, double>& rd_rates,
                   const std::map<std::string, double>& wr_rates) {

    auto [iy, ix, ih, iw] = draw_box(n, y, x, h, w, "Storage");
    if (ih <= 0 || iw <= 0) return;

    const PairCols cols{16, 17, 35, true, false};
    int row = iy;

    if (row + 2 < iy + ih) {
        nc_set(n, theme().LABEL);
        ncplane_putstr_yx(n, row, ix, "History:");
        draw_history_pair(n, row + 1, ix, iw, 5, "Write", "Read", G.disk_wr_hist, G.disk_rd_hist);
        row += 3;
    }
    if (row < iy + ih) { draw_sep(n, row, ix, iw); row++; }

    int lbl = 6;
    for (const auto& m : G.mounts)
        lbl = std::max(lbl, str_cols(m.path) + 1);

    // paths are written in full; only the percent box is guaranteed beside them
    lbl = std::max(6, std::min(lbl, iw - 6));

    const auto& fs = G.root_fs;
    const bool has_fs = fs.total_bytes > 0;
    // same basis as df: the root-reserved blocks are neither used nor available
    auto used_pct = [](const filesystemstat& f) {
        const double basis = static_cast<double>(f.used_bytes + f.avail_bytes);
        return basis > 0 ? 100.0 * static_cast<double>(f.used_bytes) / basis : 0.0;
    };

    // numbers are padded to the longest one, so units, slashes and brackets line up
    size_t used_w = 0, total_w = 0;
    auto num_w = [](ull bytes) { return fmt_bytes(bytes).find(' '); };
    auto widen = [&](const filesystemstat& f) {
        used_w  = std::max(used_w,  num_w(f.used_bytes));
        total_w = std::max(total_w, num_w(f.total_bytes));
    };
    if (has_fs) widen(fs);
    for (const auto& m : G.mounts) widen(m.fs);
    auto padded = [](ull bytes, size_t w) {
        std::string s = fmt_bytes(bytes);
        const size_t sp = s.find(' ');
        if (sp < w) s.insert(sp, w - sp, ' ');
        const size_t unit = s.size() - s.rfind(' ') - 1;
        return s + std::string(unit < 3 ? 3 - unit : 0, ' ');
    };

    auto usage_row = [&](const char* label, const filesystemstat& f, bool valid) {
        if (row >= iy + ih) return;
        const double pct = used_pct(f);
        // a width that ends at the percent box leaves the bar out
        draw_pct_row(n, row, ix, G.opt.usage_size ? lbl + 6 : iw, lbl, label, pct, valid,
                     pct_color(pct), GRAD_STORAGE);
        if (G.opt.usage_size) {
            const std::string s = valid ? padded(f.used_bytes, used_w) + " / " + padded(f.total_bytes, total_w) : "N/A";
            // left out rather than cut when it doesn't fit
            if (lbl + 8 + str_cols(s) <= iw) {
                lbr(n, row, ix + lbl + 6);
                nc_set(n, valid ? theme().FG : theme().BORDER);
                ncplane_putstr_yx(n, row, ix + lbl + 7, s.c_str());
                rbr(n, row, ix + lbl + 7 + str_cols(s));
            }
        }
        row++;
    };

    usage_row("Root:", fs, has_fs);
    for (const auto& m : G.mounts)
        usage_row(str_trunc(m.path, lbl - 1).c_str(), m.fs, true);

    if (row < iy + ih) { draw_sep(n, row, ix, iw); row++; }

    // Busy and Await only where they fit beside the rates
    const bool wide = iw >= 72;

    if (row < iy + ih) {
        draw_pair_header(n, row, ix, iw, cols, "Device", "Write/s", "Read/s");
        if (wide) {
            nc_set(n, theme().LABEL);
            ncplane_putstr_yx(n, row, ix + 52, "Busy");
            ncplane_putstr_yx(n, row, ix + 67, "Await");
        }
        row++;
    }

    auto disk_line = [&](const std::string& name, const std::string& wr_text, const std::string& rd_text) {
        if (row >= iy + ih) return;
        draw_pair_row(n, row, ix, iw, cols, name, wr_text, rd_text);
        row++;
    };

    auto disk_row = [&](const std::string& prefix, const diskstats& ds) {
        const int prefix_cols = prefix.empty() ? 0 : 2;
        const int at = row;
        disk_line(prefix + str_trunc(ds.device, 15 - prefix_cols),
                  fmt_io_rate(rate_of(wr_rates, ds.device)), fmt_io_rate(rate_of(rd_rates, ds.device)));
        if (wide && row > at) {
            const double busy = rate_of(G.last.disk_busy, ds.device);
            nc_set(n, pct_color(busy));
            ncplane_printf_yx(n, at, ix + 52, "%.0f%%", busy);
            nc_set(n, theme().FG);
            ncplane_printf_yx(n, at, ix + 67, "%.1fms", std::min(9999.0, rate_of(G.last.disk_await, ds.device)));
        }
    };

    std::vector<const diskstats*> roots;
    for (const auto& ds : cur_disk) {
        if (is_virtual_disk(ds.device)) continue;
        if (parent_of(ds.device).empty()) roots.push_back(&ds);
    }
    if (roots.empty()) disk_line("N/A", "N/A", "N/A");

    for (const auto* root : roots) {
        if (row >= iy + ih) break;
        disk_row("", *root);

        std::vector<const diskstats*> children;
        for (const auto& ds : cur_disk) {
            if (is_virtual_disk(ds.device)) continue;
            if (parent_of(ds.device) == root->device) children.push_back(&ds);
        }
        for (size_t ci = 0; ci < children.size(); ++ci) {
            if (row >= iy + ih) break;
            bool last = (ci == children.size() - 1);
            disk_row(last ? "\xe2\x94\x94\xe2\x94\x80"
                          : "\xe2\x94\x9c\xe2\x94\x80",
                     *children[ci]);
        }
    }

    if (row + 1 < iy + ih) {
        draw_sep(n, row, ix, iw);
        row++;
        const DiskTotals tot = disk_totals(cur_disk);
        disk_line("Total", tot.any ? fmt_bytes(tot.write_bytes) : "N/A",
                           tot.any ? fmt_bytes(tot.read_bytes)  : "N/A");
    }
}
