#include "executor.h"
#ifndef BREIN_ENV_ONLY
#include "policy.h"
#endif
#include <math.h>
#include <stddef.h>

#ifndef BREIN_ENV_ONLY
static Executor *policy_rng = NULL;
static Executor fallback_policy_rng = { .state = UNKNOWN_DESTINATION,
    .rng = UINT64_C(0x9e3779b97f4a7c15), .steps = 0 };
void policy_seed(uint64_t seed) { executor_seed(&fallback_policy_rng, seed); }
#endif
void executor_seed(Executor *e, uint64_t seed) {
    if (!e) return;
    e->rng = seed ? seed : UINT64_C(0x9e3779b97f4a7c15);
    e->state = UNKNOWN_DESTINATION;
    e->steps = 0;
}
uint64_t executor_random64(Executor *e) {
    uint64_t z = e->rng;
    z ^= z >> 12;
    z ^= z << 25;
    z ^= z >> 27;
    e->rng = z;
    return z * UINT64_C(2685821657736338717);
}
double executor_uniform(Executor *e) {
    return (double)(executor_random64(e) >> 11) * (1.0 / 9007199254740992.0);
}
size_t executor_uniform_index(Executor *e, size_t n) {
    /* Rejection sampling avoids modulo bias; n is bounded by allocated arrays. */
    if (!e || !n) return 0;
    uint64_t bound = (uint64_t)n;
    uint64_t threshold = (uint64_t)(-bound) % bound;
    uint64_t x;
    do { x = executor_random64(e); } while (x < threshold);
    return (size_t)(x % bound);
}
#ifndef BREIN_ENV_ONLY
void executor_bind_policy_rng(Executor *e) { policy_rng = e; }
size_t executor_policy_uniform_index(size_t n) {
    return executor_uniform_index(policy_rng ? policy_rng : &fallback_policy_rng, n);
}
#endif
ExecStatus executor_reset(Executor *e, size_t index) {
    if (!e || index >= graph_initial_count) return EXEC_UNKNOWN_STATE;
    e->state = graph_initial_states[index];
    e->steps = 0;
    return EXEC_OK;
}
static StepResult result(ExecStatus status, ActionId action, StateId previous) {
    StepResult r = {status, action, previous, previous, 0.0, 0.0, NULL, NULL};
    return r;
}
StepResult executor_step(Executor *e, ActionId decision) {
    if (!e) return result(EXEC_UNKNOWN_STATE, decision, UNKNOWN_STATE);
    StateId before = e->state;
    const BState *s = graph_find_state(before);
    if (!s) return result(EXEC_UNKNOWN_STATE, decision, before);
    if (s->goal) return result(EXEC_GOAL, decision, before);
    if (s->deadlock) return result(EXEC_DEADLOCK, decision, before);
    const BAction *a = graph_find_action(before, decision);
    if (!a) return result(EXEC_BAD_ACTION, decision, before);
    double total = 0.0;
    for (size_t i=0; i<a->outcome_count; i++) {
        const BOutcome *o = &graph_outcomes[a->outcome_first + i];
        if (!(o->probability >= 0.0) || !isfinite(o->probability) || !isfinite(o->reward))
            return result(EXEC_INVALID_DISTRIBUTION, decision, before);
        total += o->probability;
    }
    if (!isfinite(total) || fabs(total - 1.0) > 1e-9)
        return result(EXEC_INVALID_DISTRIBUTION, decision, before);
    double draw = executor_uniform(e);
    const BOutcome *chosen = NULL;
    for (size_t i=0; i<a->outcome_count; i++) {
        const BOutcome *o = &graph_outcomes[a->outcome_first + i];
        draw -= o->probability;
        if (draw < 0) { chosen = o; break; }
    }
    if (!chosen) {
        for (size_t i=a->outcome_count; i>0; --i) {
            const BOutcome *o = &graph_outcomes[a->outcome_first + i-1];
            if (o->probability > 0) { chosen = o; break; }
        }
        if (!chosen) return result(EXEC_INVALID_DISTRIBUTION, decision, before);
    }
    e->steps++;
    StepResult r = result(EXEC_OK, decision, before);
    r.next = chosen->destination;
    r.reward = chosen->reward;
    r.probability = chosen->probability;
    r.operation = chosen->operation;
    r.parameters = chosen->parameters;
    e->state = chosen->destination;
    if (r.next == UNKNOWN_DESTINATION) r.status = EXEC_UNKNOWN_DESTINATION;
    else if (!graph_find_state(r.next)) r.status = EXEC_UNKNOWN_STATE;
    else if (graph_states[r.next].goal) r.status = EXEC_GOAL;
    else if (graph_states[r.next].deadlock) r.status = EXEC_DEADLOCK;
    return r;
}
#ifndef BREIN_ENV_ONLY
StepResult executor_policy_step_observed(Executor *e, DecisionObserver observer) {
    if (!e || !graph_find_state(e->state))
        return result(EXEC_UNKNOWN_STATE, NO_ACTION, e ? e->state : UNKNOWN_STATE);
    if (graph_states[e->state].goal) return result(EXEC_GOAL, NO_ACTION, e->state);
    if (graph_states[e->state].deadlock) return result(EXEC_DEADLOCK, NO_ACTION, e->state);
    executor_bind_policy_rng(e);
    ActionId action = policy_select(e->state);
    executor_bind_policy_rng(NULL);
    if (action < 0) return result(EXEC_NO_POLICY, action, e->state);
    if (observer) observer(e->state, action);
    return executor_step(e, action);
}
StepResult executor_policy_step(Executor *e) {
    return executor_policy_step_observed(e, NULL);
}
#endif
const char *executor_status_name(ExecStatus s) {
    switch (s) {
    case EXEC_OK: return "OK";
    case EXEC_GOAL: return "GOAL";
    case EXEC_DEADLOCK: return "DEADLOCK";
    case EXEC_BAD_ACTION: return "BAD_ACTION";
    case EXEC_UNKNOWN_DESTINATION: return "UNKNOWN_DESTINATION";
    case EXEC_UNKNOWN_STATE: return "UNKNOWN_STATE";
    case EXEC_STEP_LIMIT: return "STEP_LIMIT";
    case EXEC_INVALID_DISTRIBUTION: return "INVALID_DISTRIBUTION";
    case EXEC_NO_POLICY: return "NO_POLICY";
    }
    return "INVALID_STATUS";
}
