#ifndef CONFIG_INTERNAL_H
#define CONFIG_INTERNAL_H

#include "game/config.h"

bool config_parse(const char *text, GameConfig *out_config);

#endif
