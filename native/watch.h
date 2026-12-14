#ifndef FSV_WATCH_H
#define FSV_WATCH_H
#include "core.h"
void watch_set(const Scan *scan);
int watch_changed(void);
void watch_close(void);
#endif
