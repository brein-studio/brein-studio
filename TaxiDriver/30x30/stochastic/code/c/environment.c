#include "environment.h"
void environment_init(Environment *env, uint64_t seed, unsigned long max_steps) {
    if (!env) return;
    executor_seed(&env->executor, seed);
    env->max_steps = max_steps;
    env->status = EXEC_UNKNOWN_STATE;
}
EnvObservation environment_observe(const Environment *env) {
    EnvObservation obs = {UNKNOWN_STATE, EXEC_UNKNOWN_STATE, NULL, 0, NULL, 0};
    if (!env) return obs;
    obs.state = env->executor.state;
    obs.status = env->status;
    const BState *s = graph_find_state(obs.state);
    if (!s) return obs;
    obs.variables = graph_variables + s->variable_first;
    obs.variable_count = s->variable_count;
    if (obs.status == EXEC_OK || obs.status == EXEC_STEP_LIMIT) {
        obs.actions = graph_actions + s->action_first;
        obs.action_count = s->action_count;
    }
    return obs;
}
EnvObservation environment_reset(Environment *env, size_t initial_index) {
    if (!env) return environment_observe(NULL);
    env->status = executor_reset(&env->executor, initial_index);
    if (env->status != EXEC_OK) env->executor.state = UNKNOWN_STATE;
    else {
        const BState *s = graph_find_state(env->executor.state);
        if (!s) env->status = EXEC_UNKNOWN_STATE;
        else if (s->goal) env->status = EXEC_GOAL;
        else if (s->deadlock) env->status = EXEC_DEADLOCK;
    }
    return environment_observe(env);
}
EnvStep environment_step(Environment *env, ActionId action) {
    EnvStep out = {0};
    out.observation = environment_observe(env);
    if (!env || env->status != EXEC_OK) {
        out.transition = (StepResult){out.observation.status, action, out.observation.state, out.observation.state, 0, 0, NULL, NULL};
    } else {
        out.transition = executor_step(&env->executor, action);
        /* Invalid actions are rejected without mutating the current observation. */
        if (out.transition.status != EXEC_BAD_ACTION) {
            env->status = out.transition.status;
            if (env->status == EXEC_OK && env->max_steps && env->executor.steps >= env->max_steps)
                env->status = EXEC_STEP_LIMIT;
        }
        out.observation = environment_observe(env);
    }
    out.terminated = out.observation.status == EXEC_GOAL || out.observation.status == EXEC_DEADLOCK;
    out.truncated = out.observation.status == EXEC_STEP_LIMIT;
    return out;
}
