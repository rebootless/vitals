#include "panels.h"

int network_height(const std::vector<netdev>& net) {
    const int ifaces = static_cast<int>(std::count_if(net.begin(), net.end(),
        [](const netdev& nd) { return !is_hidden_iface(nd.interface); }));
    // box, history, packets, throughput, separators and the Interfaces header
    return 15 + std::max(1, ifaces);
}

void panel_network(ncplane* n, int y, int x, int h, int w,
                   const std::vector<netdev>& cur_net,
                   const std::map<std::string, double>& rx_rates,
                   const std::map<std::string, double>& tx_rates) {

    auto [iy, ix, ih, iw] = draw_box(n, y, x, h, w, "Network");
    if (ih <= 0 || iw <= 0) return;

    // header words are 11 spaces apart, as in Storage
    const PairCols cols{20, 21, 34, false, true};
    int row = iy;

    auto header = [&](const char* name) {
        if (row >= iy + ih) return;
        draw_pair_header(n, row, ix, iw, cols, name, "RX", "TX");
        row++;
    };
    auto line = [&](const std::string& name, const std::string& rx, const std::string& tx) {
        if (row >= iy + ih) return;
        draw_pair_row(n, row, ix, iw, cols, name, rx, tx);
        row++;
    };
    auto sep = [&](int spare) {
        if (row + spare >= iy + ih) return;
        draw_sep(n, row, ix, iw);
        row++;
    };

    if (row + 2 < iy + ih) {
        nc_set(n, theme().LABEL);
        ncplane_putstr_yx(n, row, ix, "History:");
        draw_history_pair(n, row + 1, ix, iw, 2, "RX", "TX", G.net_rx_hist, G.net_tx_hist);
        row += 3;
    }
    sep(0);

    ull total_rx = 0, total_tx = 0;
    bool has_iface = false;
    for (const auto& nd : cur_net) {
        if (is_hidden_iface(nd.interface)) continue;
        has_iface = true;
        if (!counts_in_totals(nd.interface, cur_net)) continue;
        total_rx += nd.rx_bytes;
        total_tx += nd.tx_bytes;
    }

    // Link and Err/Drop only where they fit beside the rates
    const bool wide = iw >= 70;

    if (wide && row < iy + ih) {
        nc_set(n, theme().LABEL);
        ncplane_putstr_yx(n, row, ix + 47, "Link");
        ncplane_putstr_yx(n, row, ix + 62, "Err/Drop");
    }
    header("Interfaces");
    if (!has_iface) line("N/A", "N/A", "N/A");

    for (const auto& nd : cur_net) {
        if (is_hidden_iface(nd.interface)) continue;
        const int at = row;
        line(nd.interface, fmt_net_rate(rate_of(rx_rates, nd.interface)),
                           fmt_net_rate(rate_of(tx_rates, nd.interface)));
        if (wide && row > at) {
            const auto it = G.last.net_link.find(nd.interface);
            const ull bad = nd.rx_errors + nd.tx_errors + nd.rx_dropped + nd.tx_dropped;
            nc_set(n, theme().FG);
            ncplane_printf_yx(n, at, ix + 47, "%s", fmt_link(it != G.last.net_link.end() ? it->second : -1).c_str());
            nc_set(n, bad ? theme().MID : theme().FG);
            ncplane_printf_yx(n, at, ix + 62, "%llu", static_cast<unsigned long long>(bad));
        }
    }

    sep(0);

    const auto& sn = G.net_snmp;
    header("Packets");
    line("TCP", std::to_string(sn.tcp_in_segments),  std::to_string(sn.tcp_out_segments));
    line("UDP", std::to_string(sn.udp_in_datagrams), std::to_string(sn.udp_out_datagrams));

    sep(0);

    header("Throughput");
    line("Total", fmt_bytes(total_rx), fmt_bytes(total_tx));
    line("Peak",  fmt_net_rate(G.peak_rx), fmt_net_rate(G.peak_tx));
}
