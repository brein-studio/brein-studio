#ifndef BREIN_EXECUTOR_H
#define BREIN_EXECUTOR_H
#include "graph.h"
#include <stdint.h>

typedef enum {
    EXEC_OK, EXEC_GOAL, EXEC_DEADLOCK, EXEC_BAD_ACTION,
    EXEC_UNKNOWN_DESTINATION, EXEC_UNKNOWN_STATE, EXEC_STEP_LIMIT,
    EXEC_INVALID_DISTRIBUTION, EXEC_NO_POLICY
} ExecStatus;
typedef struct { StateId state; uint64_t rng; unsigned long steps; } Executor;
typedef struct {
    ExecStatus status;
    ActionId action;
    StateId previous, next;
    double reward, probability;
    const char *operation, *parameters;
} StepResult;
void executor_seed(Executor *exec, uint64_t seed);
/* Nth initial state in the exported set, zero based. */
ExecStatus executor_reset(Executor *exec, size_t initial_index);
/* Shared reproducible PRNG: stochastic policy ties and SimB environment. */
uint64_t executor_random64(Executor *exec);
double executor_uniform(Executor *exec);
size_t executor_uniform_index(Executor *exec, size_t n);
#ifndef BREIN_ENV_ONLY
/* Local execution context for policy_select tie breaking; not thread-safe. */
void executor_bind_policy_rng(Executor *exec);
size_t executor_policy_uniform_index(size_t n);
#endif
StepResult executor_step(Executor *exec, ActionId action);
#ifndef BREIN_ENV_ONLY
typedef void (*DecisionObserver)(StateId state, ActionId action);
StepResult executor_policy_step_observed(Executor *exec, DecisionObserver observer);
StepResult executor_policy_step(Executor *exec);
#endif
const char *executor_status_name(ExecStatus status);
#endif
