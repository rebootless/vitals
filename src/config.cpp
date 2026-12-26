#include "config.h"
#include "paths.h"
#include "log.h"
#include "strutil.h"
#include "theme.h"

#include <algorithm>
#include <fstream>
#include <filesystem>

namespace {

// a bad value leaves `out` as it was
void read_int(int& out, const std::string& key, const std::string& val, int lo, int hi, int lineno) {
    try {
        const int v = std::stoi(val);
        out = std::clamp(v, lo, hi);
        if (out != v) LOG_WARN("config", "%s=%d is out of range, using %d", key.c_str(), v, out);
    } catch (...) {
        LOG_WARN("config", "line %d: invalid %s \"%s\"", lineno, key.c_str(), val.c_str());
    }
}

std::string theme_name(const Settings& s) { return all_themes()[static_cast<size_t>(s.theme_idx)].name; }
const char* background(const Settings& s)    { return s.solid_bg ? "solid" : "transparent"; }
const char* corners(const Settings& s)       { return s.rounded ? "rounded" : "square"; }
const char* graph_style(const Settings& s)   { return s.braille ? "braille" : "sparkline"; }
const char* storage_usage(const Settings& s) { return s.usage_size ? "size" : "bar"; }

void set_theme(Settings& s, const std::string& name) { s.theme_idx = std::max(0, find_theme_index(name)); }

}

std::string config_summary(const Settings& s) {
    return "theme=" + theme_name(s) + " background=" + background(s) + " terminal=" + tty_force_to_string(s.tty_force) +
           " refresh=" + std::to_string(s.refresh_ms) + " log_size=" + std::to_string(s.log_mb) +
           " log_keep=" + std::to_string(s.log_keep) + " corners=" + corners(s) +
           " graph=" + graph_style(s) + " storage_usage=" + storage_usage(s) + " mirroring=" + (s.mirror ? "1" : "0");
}

Settings default_settings() {
    Settings s;
    set_theme(s, DEFAULT_THEME);
    return s;
}

Settings load_config() {
    Settings cfg = default_settings();

    std::string path = config_path();
    if (path.empty()) {
        LOG_WARN("config", "no settings path (HOME is not set), using defaults");
        return cfg;
    }

    std::ifstream f(path);
    if (!f) {
        LOG_INFO("config", "%s not found, using defaults", path.c_str());
        return cfg;
    }

    std::string line;
    int lineno = 0;
    while (std::getline(f, line)) {
        ++lineno;
        const std::string trimmed = str_trim(line);
        if (trimmed.empty() || trimmed[0] == '#') continue;

        size_t eq = line.find('=');
        if (eq == std::string::npos) {
            LOG_WARN("config", "line %d ignored (no '='): %s", lineno, line.c_str());
            continue;
        }

        std::string key = str_trim(line.substr(0, eq));
        std::string val = str_trim(line.substr(eq + 1));
        const int panel = str_starts(key, "panel_") ? panel_index(key.substr(6)) : -1;
        if (key == "theme")           set_theme(cfg, val);
        else if (key == "background") cfg.solid_bg   = (val == "solid");
        else if (key == "terminal")   cfg.tty_force   = tty_force_from_string(val);
        else if (key == "corners")    cfg.rounded     = (val == "rounded");
        else if (key == "graph_style") cfg.braille     = (val == "braille");
        else if (key == "symbol_mirroring") cfg.mirror     = (val == "true");
        else if (key == "storage_usage") cfg.usage_size    = (val == "size");
        else if (panel >= 0) {
            if (!mode_from_string(val, cfg.panels[static_cast<size_t>(panel)]))
                LOG_WARN("config", "line %d: invalid value \"%s\" for %s", lineno, val.c_str(), key.c_str());
        }
        else if (key == "refresh_ms")  read_int(cfg.refresh_ms,  key, val, 100, 60000, lineno);
        else if (key == "log_size_mb") read_int(cfg.log_mb,      key, val, 2, 1024, lineno);
        else if (key == "log_keep")    read_int(cfg.log_keep,    key, val, 1, 50, lineno);
        else {
            LOG_WARN("config", "line %d: unknown key \"%s\"", lineno, key.c_str());
        }
    }
    LOG_INFO("config", "read %s: %s", path.c_str(), config_summary(cfg).c_str());
    return cfg;
}

void save_config(const Settings& cfg) {
    std::string dir = config_dir();
    if (dir.empty()) {
        LOG_WARN("config", "settings not saved: no config directory");
        return;
    }

    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec) {
        LOG_ERROR("config", "settings not saved: cannot create %s: %s", dir.c_str(), ec.message().c_str());
        return;
    }

    // write beside the target and rename, so a crash never leaves a partial config
    const std::string path = config_path();
    const std::string tmp  = path + ".tmp";
    {
        std::ofstream f(tmp, std::ios::trunc);
        if (!f) {
            LOG_ERROR("config", "settings not saved: cannot write %s", tmp.c_str());
            return;
        }

        f << "theme=" << theme_name(cfg) << "\n";
        f << "background=" << background(cfg) << "\n";
        f << "terminal=" << tty_force_to_string(cfg.tty_force) << "\n";
        f << "refresh_ms=" << cfg.refresh_ms << "\n";
        f << "log_size_mb=" << cfg.log_mb << "\n";
        f << "log_keep=" << cfg.log_keep << "\n";
        f << "corners=" << corners(cfg) << "\n";
        f << "graph_style=" << graph_style(cfg) << "\n";
        f << "symbol_mirroring=" << (cfg.mirror ? "true" : "false") << "\n";
        f << "storage_usage=" << storage_usage(cfg) << "\n";
        for (int i = 0; i < PANEL_N; ++i)
            f << "panel_" << PANELS[i].key << "=" << mode_name(cfg.panels[static_cast<size_t>(i)]) << "\n";

        f.close();
        if (f.fail()) {
            LOG_ERROR("config", "settings not saved: write to %s failed", tmp.c_str());
            std::filesystem::remove(tmp, ec);
            return;
        }
    }
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        LOG_ERROR("config", "settings not saved: rename to %s failed: %s", path.c_str(), ec.message().c_str());
        std::filesystem::remove(tmp, ec);
        return;
    }
    LOG_DEBUG("config", "settings saved to %s", path.c_str());
}
