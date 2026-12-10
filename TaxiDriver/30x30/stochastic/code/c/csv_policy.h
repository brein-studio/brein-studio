#ifndef BREIN_CSV_POLICY_H
#define BREIN_CSV_POLICY_H
#include "graph.h"
int csv_policy_load(const char *path);
size_t csv_policy_candidates(StateId state, const ActionId **actions);
void csv_policy_free(void);
#endif
