#pragma once

#include "settings.h"

#include <string>

Settings default_settings();

Settings load_config();

// one line of the values for the log
std::string config_summary(const Settings& s);

void save_config(const Settings& s);
