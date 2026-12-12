#ifndef BREIN_GRAPH_H
#define BREIN_GRAPH_H
#include <stddef.h>
#include <stdbool.h>

typedef int StateId;
typedef int ActionId;
#define NO_ACTION (-1)
#define UNKNOWN_STATE (-2)
#define UNKNOWN_DESTINATION (-1)

typedef struct {
    const char *name, *value;
} BVariable;
typedef struct {
    StateId id;
    size_t variable_first, variable_count, action_first, action_count;
    bool initial, goal, deadlock;
} BState;
typedef struct {
    ActionId id;
    StateId source;
    const char *key, *label;
    size_t outcome_first, outcome_count;
} BAction;
typedef struct {
    StateId destination;
    double probability, reward;
    const char *operation, *parameters;
} BOutcome;

extern const BState graph_states[];
extern const BAction graph_actions[];
extern const BOutcome graph_outcomes[];
extern const BVariable graph_variables[];
extern const StateId graph_initial_states[];
extern const size_t graph_state_count, graph_action_count, graph_outcome_count;
extern const size_t graph_initial_count;
extern const bool graph_closed, graph_prob_exhaustive;
const BState *graph_find_state(StateId id);
const BAction *graph_find_action(StateId state, ActionId action);
#endif
