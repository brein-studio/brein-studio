# BRein Studio standalone export — 3.3.6

`metadata.json` records the graph, local IDs, policy and learning export status.
ENVIRONMENT provides the graph API. POLICY provides the saved decision table.
BOTH combines them for replay and can also provide an independent trainer.

## Replay and environment execution

Run `make` first. Replay the exported policy with `./brein_agent --auto --verbose`. Replay an external Q-table with `./brein_agent --auto --verbose --policy learned_q.csv`.

C environments expose `environment.h`. Python environments expose `environment.py`
and an optional Gymnasium adapter that requires action masking. State and action
IDs are local to the graph. Unknown destinations remain execution errors.
Graph certification is relative to the ProB configuration and exported scope.

## Standalone retraining

Build with `make dynaqplus` and run `./dynaqplus`.

Autonomous training requires a closed graph with certified complete exploration.
On partial graphs, BOTH can provide the environment and policy for replay.
SARSA, Dyna-Q and Dyna-Q+ trainers are generated only on complete graphs. The Q-learning
trainer retains its execution-time completeness check.

When a trainer is present, `--help` lists the overrides. Use `--q-output FILE`
to create a new CSV with the graph fingerprint, Q values and greedy ties.
Actions with no real or simulated TD update retain Q0. The trainer starts from the selected run's saved
alpha, gamma, Q0, epsilon schedule, initial sampling mode and original ProB
start order, episode and step limits, real transition budget and empirical
stability settings. A run with an unspecified seed uses the export seed.
C compiles these settings from `training_config.h`. Python reads
`training_config.json`. The JSON also records the original run's observed effort.
For a fixed interaction budget, use `--interactions N --no-convergence`
with a sufficient episode cap.

Dyna-Q starts with an empty empirical model and initializes every Q value to Q0.
After each real interaction it performs the saved `planningSteps` simulated TD
updates. Override this with `--planning-steps N` (zero is valid). Only real
interactions consume the transition budget. GOAL and deadlock have zero bootstrap.
A nonterminal step or budget limit retains the successor bootstrap. SARSA uses
its selected next action for that bootstrap and discards the action on reset.

Dyna-Q+ also starts with an empty model. When an operational state becomes the
source of a real interaction, its enabled untried actions enter planning as
zero-reward self-loops. The first real observation replaces the corresponding
self-loop, and subsequent observations accumulate by frequency. Only real
interactions advance the clock and update the executed action's last visit.
The trainer uses the saved `kappa` and adds `kappa * sqrt(time - lastVisit)`
to simulated rewards. Override it with `--kappa NUMBER` using a finite
nonnegative number. With `--kappa 0`, untried actions still enter planning.

The Dyna-Q and Dyna-Q+ C summary is a text line beginning with `training`, followed by
`key=value` fields including `interactions`, `planning_updates`, `goals`,
`deadlocks`, `truncated`, `budget_stops`, `stop` and `seconds`. Python prints
a JSON object with `interactions`, `planning_updates`, `observed_pairs`,
`outcomes`, `stop` and `training_seconds`. The `observed_pairs` field counts
state-action pairs tried in the real environment. Both runtimes report completed episodes.
The C timer includes trainer setup and cleanup. The Python timer covers the
training loop. RNG and action order can affect trajectories across runtimes.

Learning export status: DYNA_Q_PLUS
