#include "draw_tty.h"

#include <algorithm>

void draw_bar_tty(ncplane* n, int y, int x, int w, double fill, GradType gt) {
    if (w <= 0) return;
    fill = std::clamp(fill, 0.0, 1.0);

    int full = static_cast<int>(fill * w + 0.5);
    uint32_t col = grad_color(gt, fill);

    if (full > 0) {
        nc_set(n, col, NCSTYLE_BOLD);
        std::string filled(static_cast<size_t>(full), '#');
        ncplane_putstr_yx(n, y, x, filled.c_str());
    }
    if (full < w) {
        nc_set(n, theme().BAR_EMPTY);
        std::string empty(static_cast<size_t>(w - full), '.');
        ncplane_putstr_yx(n, y, x + full, empty.c_str());
    }
}

const char* glyph_down() { return G.tty_active ? "v" : "\xe2\x96\xbc"; }
const char* glyph_up()   { return G.tty_active ? "^" : "\xe2\x96\xb2"; }
const char* deg_suffix() { return G.tty_active ? "C" : "\xc2\xb0" "C"; }
const char* glyph_branch(bool last) {
    if (G.tty_active) return last ? "`-" : "|-";
    return last ? "\xe2\x94\x94\xe2\x94\x80" : "\xe2\x94\x9c\xe2\x94\x80";
}
const char* glyph_vline() { return G.tty_active ? "|" : "\xe2\x94\x82"; }
const char* glyph_scroll(bool thumb) {
    if (G.tty_active) return thumb ? "#" : ".";
    return thumb ? "\xe2\x96\x88" : "\xe2\x96\x91";
}
const char* glyph_check() { return G.tty_active ? "x" : "\xe2\x9c\x93"; }
