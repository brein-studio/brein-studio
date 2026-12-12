#ifndef BREIN_POLICY_H
#define BREIN_POLICY_H
#include "graph.h"
#include <stdint.h>
/* UNKNOWN_STATE for invalid IDs; NO_ACTION for uncovered or terminal states. */
ActionId policy_select(StateId state);
/* Optional RNG seed for direct callers not using an Executor. */
void policy_seed(uint64_t seed);
/* The exact greedy maxima or explicit PI/MPI decision (no random draw). */
size_t policy_candidates(StateId state, const ActionId **actions);
#endif
