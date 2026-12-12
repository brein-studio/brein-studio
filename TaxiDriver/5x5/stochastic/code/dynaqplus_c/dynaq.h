#ifndef BREIN_DYNAQ_H
#define BREIN_DYNAQ_H

#include "graph.h"
#include <stdint.h>

typedef enum { DYNAQ_FIXED, DYNAQ_RANDOM, DYNAQ_ROUND_ROBIN } DynaQInitialMode;

typedef struct {
    double alpha, gamma, initial_q;
    double epsilon, epsilon_min, epsilon_decay_rate;
    bool epsilon_decay, reward_stability, policy_stability;
    int64_t planning_steps;
    uint64_t seed, episodes, transition_budget;
    unsigned long steps_per_episode;
    DynaQInitialMode initial_mode;
    const size_t *initial_indices; /* Ordered indices into graph_initial_states. */
    size_t initial_count;
} DynaQConfig;

typedef struct {
    uint64_t episodes, interactions, planning_updates;
    uint64_t goals, deadlocks, truncated, budget_stops;
    size_t observed_pairs;
    const char *stop;
} DynaQStats;

/* Train from Q0 and an empty model on the linked, certified complete graph.
   The caller supplies graph_action_count entries in q, indexed by ActionId.
   Returns NULL on success or a static error message. Use q and stats on success. */
const char *dynaq_train(const DynaQConfig *config, double *q, DynaQStats *stats);
/* Same graph, Q and stats contract as dynaq_train, with Dyna-Q+ planning. */
const char *dynaqplus_train(const DynaQConfig *config, double kappa, double *q, DynaQStats *stats);

#endif
