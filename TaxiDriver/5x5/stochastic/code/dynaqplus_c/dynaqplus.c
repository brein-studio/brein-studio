/* Standalone Dyna-Q and Dyna-Q+ training on a frozen BRein environment. */
#include "dynaq.h"
#include "environment.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(FLT_RADIX == 2 && DBL_MANT_DIG == 53 && DBL_MAX_EXP == 1024
               && sizeof(double) == sizeof(uint64_t), "Dyna-Q requires binary64 rewards");
_Static_assert(SIZE_MAX <= UINT64_MAX, "Dyna-Q sampling requires size_t of at most 64 bits");

typedef enum { DYNAQ, DYNAQ_PLUS } DynaQAlgorithm;

typedef struct {
    DynaQAlgorithm algorithm;
    double kappa;
} DynaMode;

typedef struct {
    StateId destination;
    double reward;
    bool terminal;
} Experience;

typedef struct {
    Experience experience;
    uint64_t count;
} EmpiricalOutcome;

typedef struct {
    EmpiricalOutcome *outcomes;
    size_t count, capacity;
    uint64_t total;
    bool hypothetical;
    StateId source;
    uint64_t last_visit;
} EmpiricalPair;

typedef struct {
    /* Each exported ActionId identifies one source state and logical action. */
    EmpiricalPair *by_action;
    ActionId *plannable;
    size_t count;
    size_t observed_count;
} EmpiricalModel;

typedef struct {
    bool written, previous_written;
} StateCheckpoint;

enum { REWARD_WINDOW = 20, CHECKPOINT_PERIOD = 100 };

static bool same_experience(Experience a, Experience b) {
    return a.destination == b.destination && a.terminal == b.terminal
        && memcmp(&a.reward, &b.reward, sizeof a.reward) == 0;
}

static void model_register(EmpiricalModel *model, StateId source, ActionId action) {
    EmpiricalPair *pair = &model->by_action[action];
    if (pair->hypothetical || pair->total) return;
    pair->hypothetical = true;
    pair->source = source;
    model->plannable[model->count++] = action;
}

static const char *model_observe(EmpiricalModel *model, ActionId action, Experience experience) {
    EmpiricalPair *pair = &model->by_action[action];
    if (pair->total == UINT64_MAX) return "Dyna-Q empirical counter overflow";
    for (size_t i = 0; i < pair->count; ++i) {
        EmpiricalOutcome *outcome = &pair->outcomes[i];
        if (same_experience(outcome->experience, experience)) {
            /* Every individual count is bounded by the pair total. */
            ++outcome->count;
            ++pair->total;
            return NULL;
        }
    }

    if (pair->count == pair->capacity) {
        if (pair->capacity > SIZE_MAX / sizeof *pair->outcomes / 2)
            return "Dyna-Q empirical outcome capacity overflow";
        size_t capacity = pair->capacity ? 2 * pair->capacity : 1;
        EmpiricalOutcome *outcomes = realloc(pair->outcomes, capacity * sizeof *outcomes);
        if (!outcomes) return "Cannot allocate Dyna-Q empirical outcomes";
        pair->outcomes = outcomes;
        pair->capacity = capacity;
    }
    if (pair->total == 0) {
        if (!pair->hypothetical) model->plannable[model->count++] = action;
        pair->hypothetical = false;
        ++model->observed_count;
    }
    pair->outcomes[pair->count++] = (EmpiricalOutcome){experience, 1};
    ++pair->total;
    return NULL;
}

/* xorshift64* emits 1..UINT64_MAX. Keep a whole number of intervals of length
   bound before reducing to a rank. The caller supplies a positive bound. */
static uint64_t sample_rank(Executor *rng, uint64_t bound) {
    uint64_t last = UINT64_MAX - UINT64_MAX % bound;
    uint64_t draw;
    do { draw = executor_random64(rng); } while (draw > last);
    return (draw - 1) % bound;
}

static const Experience *outcome_at_rank(const EmpiricalPair *pair, uint64_t rank) {
    for (size_t i = 0; i < pair->count; ++i) {
        const EmpiricalOutcome *outcome = &pair->outcomes[i];
        if (rank < outcome->count) return &outcome->experience;
        rank -= outcome->count;
    }
    return NULL;
}

static ActionId sample_pair(const EmpiricalModel *model, Executor *rng) {
    return model->plannable[sample_rank(rng, model->count)];
}

static double maximum(const BAction *actions, size_t count, const double *q) {
    double best = -INFINITY;
    for (size_t i = 0; i < count; ++i) {
        double value = q[actions[i].id];
        if (value > best) best = value;
    }
    return best;
}

static ActionId epsilon_greedy(const EnvObservation *obs, const double *q,
                               Executor *rng, double epsilon) {
    if (executor_uniform(rng) < epsilon)
        return obs->actions[executor_uniform_index(rng, obs->action_count)].id;

    double best = maximum(obs->actions, obs->action_count, q);
    size_t ties = 0;
    for (size_t i = 0; i < obs->action_count; ++i)
        if (q[obs->actions[i].id] == best) ++ties;
    size_t rank = executor_uniform_index(rng, ties);
    for (size_t i = 0; i < obs->action_count; ++i) {
        ActionId action = obs->actions[i].id;
        if (q[action] == best && rank-- == 0) return action;
    }
    return NO_ACTION;
}

static const char *td_update(const DynaQConfig *cfg, double *q, ActionId action,
                             const Experience *experience) {
    double future = 0.0;
    if (!experience->terminal) {
        const BState *next = graph_find_state(experience->destination);
        if (!next || next->action_count == 0) return "Invalid nonterminal Dyna-Q successor";
        future = maximum(graph_actions + next->action_first, next->action_count, q);
    }
    double updated = q[action] + cfg->alpha * (experience->reward + cfg->gamma * future - q[action]);
    if (!isfinite(updated)) return "Non-finite Dyna-Q value";
    q[action] = updated;
    return NULL;
}

static const char *plan(const DynaQConfig *cfg, const EmpiricalModel *model, double *q,
                         Executor *rng, uint64_t *updates, uint64_t time, DynaMode mode) {
    for (int64_t i = 0; i < cfg->planning_steps; ++i) {
        ActionId action = sample_pair(model, rng);
        const EmpiricalPair *pair = &model->by_action[action];
        Experience experience = {pair->source, 0.0, false};
        if (pair->hypothetical) {
            /* Consume the outcome draw for a singleton, as for a real histogram. */
            (void)sample_rank(rng, 1);
        } else {
            const Experience *sample = outcome_at_rank(pair, sample_rank(rng, pair->total));
            if (!sample) return "Invalid Dyna-Q empirical histogram";
            experience = *sample;
        }
        if (mode.algorithm == DYNAQ_PLUS && mode.kappa != 0.0)
            experience.reward += mode.kappa * sqrt((double)(time - pair->last_visit));
        const char *error = td_update(cfg, q, action, &experience);
        if (error) return error;
        ++*updates;
    }
    return NULL;
}

/* A checkpoint includes every greedy action at each state with a Q write. */
static bool same_checkpoint(const double *q, StateCheckpoint *states, bool *previous_greedy) {
    bool any = false, same = true;
    for (size_t i = 0; i < graph_state_count; ++i) {
        StateCheckpoint *state = &states[i];
        if (state->written != state->previous_written) same = false;
        state->previous_written = state->written;
        if (!state->written) continue;

        any = true;
        const BState *s = &graph_states[i];
        const BAction *actions = graph_actions + s->action_first;
        double best = maximum(actions, s->action_count, q);
        for (size_t j = 0; j < s->action_count; ++j) {
            ActionId action = actions[j].id;
            bool greedy = q[action] == best;
            if (previous_greedy[action] != greedy) same = false;
            previous_greedy[action] = greedy;
        }
    }
    return any && same;
}

static bool stable_rewards(const double *rewards, const bool *goals, uint64_t episodes) {
    if (episodes < 100) return false;
    double mean = 0.0, sum_squared = 0.0;
    for (size_t i = 0; i < REWARD_WINDOW; ++i) {
        if (!goals[i]) return false;
        mean += rewards[i];
    }
    mean /= (double)REWARD_WINDOW;
    if (fabs(mean) < 1e-9) return false;
    for (size_t i = 0; i < REWARD_WINDOW; ++i) {
        double deviation = rewards[i] - mean;
        sum_squared += deviation * deviation;
    }
    return sqrt(sum_squared / (double)REWARD_WINDOW) / fabs(mean) < 0.01;
}

static size_t initial_index(const DynaQConfig *cfg, Executor *rng, uint64_t episode) {
    size_t k = 0;
    if (cfg->initial_mode == DYNAQ_RANDOM) k = executor_uniform_index(rng, cfg->initial_count);
    if (cfg->initial_mode == DYNAQ_ROUND_ROBIN) k = (size_t)(episode % cfg->initial_count);
    return cfg->initial_indices[k];
}

static const char *train(const DynaQConfig *cfg, double *q, DynaQStats *stats,
                          EmpiricalModel *model, StateCheckpoint *states, bool *previous_greedy,
                          DynaMode mode) {
    Environment env;
    Executor agent_rng, start_rng;
    environment_init(&env, cfg->seed ^ UINT64_C(0x5DEECE66D), cfg->steps_per_episode);
    executor_seed(&agent_rng, cfg->seed);
    executor_seed(&start_rng, cfg->seed ^ UINT64_C(0x49A1B2C3D4E5));

    double rewards[REWARD_WINDOW] = {0};
    bool goals[REWARD_WINDOW] = {false};
    unsigned matching = 0;
    stats->stop = "EPISODE_LIMIT";

    for (uint64_t ep = 0; ep < cfg->episodes && stats->interactions < cfg->transition_budget; ++ep) {
        EnvObservation obs = environment_reset(&env, initial_index(cfg, &start_rng, ep));
        double epsilon = cfg->epsilon;
        if (cfg->epsilon_decay)
            epsilon = cfg->epsilon_min + (epsilon - cfg->epsilon_min) * exp(-cfg->epsilon_decay_rate * (double)ep);
        double total_reward = 0.0;

        while (obs.status == EXEC_OK && stats->interactions < cfg->transition_budget) {
            if (!obs.action_count) return "Dyna-Q state has no available action";
            if ((uint64_t)cfg->planning_steps > UINT64_MAX - stats->planning_updates)
                return "Dyna-Q planning counter overflow";
            if (mode.algorithm == DYNAQ_PLUS) {
                for (size_t i = 0; i < obs.action_count; ++i)
                    model_register(model, obs.state, obs.actions[i].id);
            }
            ActionId action = epsilon_greedy(&obs, q, &agent_rng, epsilon);
            EnvStep step = environment_step(&env, action);
            ExecStatus status = step.transition.status;
            if (status != EXEC_OK && status != EXEC_GOAL && status != EXEC_DEADLOCK)
                return executor_status_name(status);

            Experience experience = {step.transition.next, step.transition.reward, step.terminated};
            const char *error = td_update(cfg, q, action, &experience);
            if (error) return error;
            states[obs.state].written = true;
            total_reward += experience.reward;
            ++stats->interactions;

            error = model_observe(model, action, experience);
            if (error) return error;
            if (mode.algorithm == DYNAQ_PLUS)
                model->by_action[action].last_visit = stats->interactions;
            /* Complete planning even if the real step ended the episode or budget. */
            error = plan(cfg, model, q, &agent_rng, &stats->planning_updates, stats->interactions, mode);
            if (error) return error;
            obs = step.observation;
        }

        ++stats->episodes;
        goals[ep % REWARD_WINDOW] = obs.status == EXEC_GOAL;
        rewards[ep % REWARD_WINDOW] = total_reward;
        switch (obs.status) {
        case EXEC_GOAL: ++stats->goals; break;
        case EXEC_DEADLOCK: ++stats->deadlocks; break;
        case EXEC_STEP_LIMIT: ++stats->truncated; break;
        case EXEC_OK: ++stats->budget_stops; break;
        default: return executor_status_name(obs.status);
        }

        /* These empirical criteria detect repeated observations on the learned scope. */
        if (cfg->reward_stability && ep % CHECKPOINT_PERIOD == 0) {
            if (cfg->policy_stability)
                matching = same_checkpoint(q, states, previous_greedy) ? matching + (matching < 2) : 0;
            if (stable_rewards(rewards, goals, stats->episodes) && (!cfg->policy_stability || matching >= 2)) {
                stats->stop = cfg->policy_stability ? "REWARD_AND_GREEDY_STABILITY" : "REWARD_STABILITY";
                break;
            }
        }
        if (stats->interactions == cfg->transition_budget) stats->stop = "TRANSITION_BUDGET";
    }
    stats->observed_pairs = model->observed_count;
    return NULL;
}

static bool unit_interval(double value) {
    return value >= 0.0 && value <= 1.0;
}

static const char *train_on_graph(const DynaQConfig *cfg, double *q, DynaQStats *stats, DynaMode mode) {
    if (!graph_closed || !graph_prob_exhaustive) return "Training requires a certified complete graph";
    if (!cfg || !stats || (graph_action_count && !q)) return "Missing Dyna-Q training arguments";
    if (mode.algorithm == DYNAQ_PLUS && (!isfinite(mode.kappa) || mode.kappa < 0.0))
        return "Invalid Dyna-Q+ kappa";
    if (cfg->planning_steps < 0) return "Dyna-Q planning steps must be nonnegative";
    if (!cfg->episodes || !cfg->steps_per_episode || !cfg->transition_budget)
        return "Dyna-Q episode, step and interaction limits must be positive";
    if (!unit_interval(cfg->alpha) || !unit_interval(cfg->gamma) || !isfinite(cfg->initial_q)
        || !unit_interval(cfg->epsilon) || !unit_interval(cfg->epsilon_min)
        || !isfinite(cfg->epsilon_decay_rate) || cfg->epsilon_decay_rate < 0.0)
        return "Invalid Dyna-Q learning parameters";
    if (!cfg->initial_indices || !cfg->initial_count
        || cfg->initial_mode < DYNAQ_FIXED || cfg->initial_mode > DYNAQ_ROUND_ROBIN)
        return "Invalid Dyna-Q initial pool or mode";
    for (size_t i = 0; i < cfg->initial_count; ++i)
        if (cfg->initial_indices[i] >= graph_initial_count) return "Invalid Dyna-Q initial index";

    size_t actions = graph_action_count ? graph_action_count : 1;
    EmpiricalModel model = { .by_action = calloc(actions, sizeof *model.by_action),
                             .plannable = calloc(actions, sizeof *model.plannable) };
    StateCheckpoint *states = calloc(graph_state_count, sizeof *states);
    bool *previous_greedy = calloc(actions, sizeof *previous_greedy);
    const char *error = "Cannot allocate Dyna-Q training tables";
    if (model.by_action && model.plannable && states && previous_greedy) {
        *stats = (DynaQStats){0};
        for (size_t i = 0; i < graph_action_count; ++i) q[i] = cfg->initial_q;
        error = train(cfg, q, stats, &model, states, previous_greedy, mode);
        for (size_t i = 0; i < model.count; ++i) free(model.by_action[model.plannable[i]].outcomes);
    }
    free(model.by_action);
    free(model.plannable);
    free(states);
    free(previous_greedy);
    return error;
}

const char *dynaq_train(const DynaQConfig *cfg, double *q, DynaQStats *stats) {
    return train_on_graph(cfg, q, stats, (DynaMode){DYNAQ, 0.0});
}

const char *dynaqplus_train(const DynaQConfig *cfg, double kappa, double *q, DynaQStats *stats) {
    return train_on_graph(cfg, q, stats, (DynaMode){DYNAQ_PLUS, kappa});
}

#ifndef BREIN_DYNAQ_LIBRARY
#include "graph_fingerprint.h"
#include "training_config.h"
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <time.h>

#ifndef TRAIN_DYNA_ALGORITHM
#define TRAIN_DYNA_ALGORITHM DYNAQ
#endif
#ifndef TRAIN_KAPPA
#define TRAIN_KAPPA 0.0
#endif

static bool parse_integer(const char *text, bool allow_signed_seed, uint64_t *value) {
    bool negative = *text == '-';
    const char *digits = text + (negative || *text == '+');
    if ((negative && !allow_signed_seed) || *digits < '0' || *digits > '9') return false;
    char *end;
    errno = 0;
    uintmax_t magnitude = strtoumax(digits, &end, 10);
    if (errno || *end || magnitude > UINT64_MAX
        || (negative && magnitude > (uint64_t)INT64_MAX + 1)) return false;
    *value = negative ? UINT64_C(0) - (uint64_t)magnitude : (uint64_t)magnitude;
    return true;
}

static bool save_q(const char *path, const double *q) {
    FILE *csv = fopen(path, "wx");
    if (!csv) {
        perror(path);
        return false;
    }
    fprintf(csv, "# graph_sha256=%s\nstate,action,q_value,greedy\n", BREIN_GRAPH_SHA256);
    for (size_t i = 0; i < graph_state_count; ++i) {
        const BState *s = &graph_states[i];
        if (s->goal || s->deadlock || !s->action_count) continue;
        const BAction *actions = graph_actions + s->action_first;
        double best = maximum(actions, s->action_count, q);
        for (size_t j = 0; j < s->action_count; ++j) {
            ActionId action = actions[j].id;
            fprintf(csv, "%d,%d,%.17g,%d\n", s->id, action, q[action], q[action] == best);
        }
    }
    bool failed = ferror(csv);
    if (fclose(csv) != 0 || failed) {
        fprintf(stderr, "Cannot write Q values to %s\n", path);
        return false;
    }
    return true;
}

int main(int argc, char **argv) {
    DynaQConfig cfg = {
        .alpha = TRAIN_ALPHA, .gamma = TRAIN_GAMMA, .initial_q = TRAIN_INITIAL_Q,
        .epsilon = TRAIN_EPSILON, .epsilon_min = TRAIN_EPSILON_MIN,
        .epsilon_decay_rate = TRAIN_DECAY_RATE, .epsilon_decay = TRAIN_DECAY,
        .reward_stability = TRAIN_CONVERGENCE, .policy_stability = TRAIN_POLICY_STABILITY,
        .planning_steps = TRAIN_PLANNING_STEPS, .seed = TRAIN_SEED, .episodes = TRAIN_EPISODES,
        .transition_budget = TRAIN_BUDGET, .steps_per_episode = TRAIN_STEPS,
        .initial_mode = TRAIN_INITIAL_MODE, .initial_indices = training_initial_indices,
        .initial_count = TRAIN_INITIAL_COUNT
    };
    const DynaQAlgorithm algorithm = TRAIN_DYNA_ALGORITHM;
    double kappa = TRAIN_KAPPA;
    const char *output = NULL;
    for (int i = 1; i < argc; ++i) {
        const char *option = argv[i];
        if (strcmp(option, "--help") == 0) {
            printf("Usage: ./%s [--episodes N] [--seed N] [--steps N] [--interactions N]"
                   " [--planning-steps N]%s [--no-convergence] [--q-output FILE]\n",
                   algorithm == DYNAQ_PLUS ? "dynaqplus" : "dynaq",
                   algorithm == DYNAQ_PLUS ? " [--kappa NUMBER]" : "");
            return 0;
        }
        if (strcmp(option, "--no-convergence") == 0) {
            cfg.reward_stability = false;
            continue;
        }
        if (++i == argc) {
            fprintf(stderr, "Missing value: %s\n", option);
            return 2;
        }
        if (strcmp(option, "--q-output") == 0) {
            output = argv[i];
            continue;
        }
        if (algorithm == DYNAQ_PLUS && strcmp(option, "--kappa") == 0) {
            char *end;
            kappa = strtod(argv[i], &end);
            if (end == argv[i] || *end || strpbrk(argv[i], "xX") ||
                !isfinite(kappa) || kappa < 0.0) {
                fprintf(stderr, "Invalid kappa: %s\n", argv[i]);
                return 2;
            }
            continue;
        }
        bool seed = strcmp(option, "--seed") == 0;
        uint64_t n;
        if (!parse_integer(argv[i], seed, &n)) {
            fprintf(stderr, "Invalid integer for %s: %s\n", option, argv[i]);
            return 2;
        }
        if (seed) cfg.seed = n;
        else if (strcmp(option, "--episodes") == 0) cfg.episodes = n;
        else if (strcmp(option, "--interactions") == 0) cfg.transition_budget = n;
        else if (strcmp(option, "--steps") == 0 && n <= ULONG_MAX) cfg.steps_per_episode = (unsigned long)n;
        else if (strcmp(option, "--planning-steps") == 0 && n <= INT64_MAX) cfg.planning_steps = (int64_t)n;
        else {
            fprintf(stderr, "Unknown option or out of range: %s\n", option);
            return 2;
        }
    }

    double *q = calloc(graph_action_count ? graph_action_count : 1, sizeof *q);
    if (!q) {
        fputs("Cannot allocate Dyna-Q values\n", stderr);
        return 2;
    }
    DynaQStats stats;
    struct timespec start, end;
    bool timed = timespec_get(&start, TIME_UTC) == TIME_UTC;
    const char *error = algorithm == DYNAQ_PLUS ? dynaqplus_train(&cfg, kappa, q, &stats)
                                              : dynaq_train(&cfg, q, &stats);
    if (error) {
        fprintf(stderr, "%s\n", error);
        free(q);
        return 2;
    }
    double elapsed = 0.0;
    if (timed && timespec_get(&end, TIME_UTC) == TIME_UTC) {
        double seconds = difftime(end.tv_sec, start.tv_sec);
        double fractional = (double)(end.tv_nsec - start.tv_nsec) / 1e9;
        elapsed = fmax(0.0, seconds + fractional);
    }
    bool saved = !output || save_q(output, q);
    free(q);
    if (!saved) return 2;
    printf("training episodes=%" PRIu64 " interactions=%" PRIu64 " planning_updates=%" PRIu64
           " goals=%" PRIu64 " deadlocks=%" PRIu64 " truncated=%" PRIu64
           " budget_stops=%" PRIu64 " stop=%s seconds=%.9f\n",
           stats.episodes, stats.interactions, stats.planning_updates, stats.goals,
           stats.deadlocks, stats.truncated, stats.budget_stops, stats.stop, elapsed);
    return 0;
}
#endif
