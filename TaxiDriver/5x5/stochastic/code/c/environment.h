#ifndef BREIN_ENVIRONMENT_H
#define BREIN_ENVIRONMENT_H
#include "executor.h"
/* Views into immutable generated tables, valid for the lifetime of the program.
   Terminal states expose no actions. Truncated states expose their underlying
   actions for value bootstrapping, but require reset before another step. */
typedef struct {
    StateId state;
    ExecStatus status;
    const BVariable *variables;
    size_t variable_count;
    const BAction *actions;
    size_t action_count;
} EnvObservation;

typedef struct {
    StepResult transition;
    EnvObservation observation;
    bool terminated; /* GOAL / DEADLOCK only */
    bool truncated;  /* explicit step bound only */
} EnvStep;

typedef struct {
    Executor executor;
    unsigned long max_steps; /* 0 = no execution bound */
    ExecStatus status;
} Environment;
void environment_init(Environment *env, uint64_t seed, unsigned long max_steps);
EnvObservation environment_reset(Environment *env, size_t initial_index);
EnvObservation environment_observe(const Environment *env);
EnvStep environment_step(Environment *env, ActionId action);
#endif
