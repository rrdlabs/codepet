#pragma once

#include <stdbool.h>

void escape_init(void);
void escape_reset(void);
int escape_feed(char c);
void escape_get_params(int *params, int *count);
const char *escape_get_string(void);
char escape_get_final(void);
bool escape_is_csi(void);
