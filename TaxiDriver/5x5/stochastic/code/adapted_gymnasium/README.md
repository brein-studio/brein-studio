# SafeCab 5×5 — Gymnasium, BRein Studio 3.3.6 protocol

Independent Python model of the stochastic MultiInit Taxi Driver environment.
The model computes its own transitions. `reference_graph.json` is used only
by `validate.py`. `training_config.json` contains the parameters of the
selected BRein Studio 3.3.6 Q-learning export and its ordered initial pool,
translated into semantic state tuples (not exported transition tables).

## Install / validate

Use the existing virtual environment if already installed. Otherwise:

```sh
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r requirements.txt
```

```sh
python validate.py
python test_protocol.py
```

The generic Gymnasium `check_env` samples from the entire action space without
respecting action masks. It can therefore fail on this intentionally masked
environment: disabled actions are rejected, rather than introducing artificial
self-loops or penalties absent from B. The supplied protocol tests exercise
seeded resets and steps with enabled actions on all 252 starts instead.

## Training

Automatic stopping (same parameters and stopping rules as the exported C and
Python Q-learning programs):

```sh
python train.py --eval-episodes 0 --output results_auto_v336
```

With separate evaluation of the frozen greedy policy (25,000 episodes):

```sh
python train.py --output results_auto_eval_v336
```

Exact interaction budget, without early stopping:

```sh
python train.py --interactions 53922 --no-convergence --eval-episodes 0 --output results_fixed_v336
```

Exact episode budget, without early stopping (subject to transition budget):

```sh
python train.py --episodes 2301 --no-convergence --output results_episodes_v336
```

Reward-only early stopping: `--no-policy-stability`. The `--no-convergence`
flag disables both automatic stopping conditions but still computes checkpoints,
as the exported programs do. `--help` lists all overrides, including `--seed`,
`--alpha`, `--gamma`, `--epsilon`, `--epsilon-decay`, `--epsilon-min`,
`--epsilon-decay-rate`, `--initial-q`, `--steps` (alias `--horizon`) and
`--initial-mode` (`round_robin`, `random`/`uniform`, `fixed`).

Default: alpha=.2, gamma=.95, epsilon=.1 (constant), Q0=0, seed=42,
30,000 episodes maximum, 80 steps per episode, transition budget 2^63-1,
round-robin in the exact exported initial-state order. Agent, environment and
random initial selection have separate random streams. Greedy ties are resolved
uniformly; the maximum in the Q update is restricted to enabled actions. A
truncated episode still bootstraps, as it is not an MDP terminal state.

Checks occur at zero-based episode indices 0, 100, 200, ... (completed episodes
1, 101, 201, ...). Reward stability requires at least 100 completed episodes,
all last 20 episodes reaching Goal, absolute mean cumulative undiscounted reward
at least 1e-9, and population standard deviation divided by absolute mean below
0.01. Greedy-policy stability requires three identical nonempty snapshots (two
matching intervals), including all greedy ties and the set of observed decision
states. These are stopping heuristics, not an optimality certificate.

## Repeated measurements

Use identical seeds, limits and stopping modes across all four implementations.
For instance, on the same machine, from this directory:

```sh
for seed in 42 43 44 45 46; do
  python train.py --seed "$seed" --eval-episodes 0 --output "results_auto_seed_$seed"
done
```

At automatic stopping, compare the actual interaction counts, learning times,
and times per interaction, and separately evaluate policy quality. For a fixed
workload comparison, use `--interactions 53922 --no-convergence` for all systems
that support it. Seeds do not imply identical random draws across languages.

`summary.json` records actual counts, stopping reason, timing, configuration and
versions. `training.csv` and `checkpoints.csv` give per-episode and stability
statistics. `q_values.npy`, `states.json` and `decision_states.json` describe
learned values. Construction, training, evaluation and file I/O are separate.
Training includes in-memory telemetry, action masking and stability checks;
therefore timings describe the tested implementations, not intrinsic language
performance. Existing output directories with the same name are overwritten;
use new names for new experiments.

Evaluation is unchanged: frozen greedy policy, 25,000 episodes by default,
uniform initial-state sampling, horizon 100, random fallback for unobserved
decision states, separate seeded RNGs. Use `--eval-episodes 0` for training-only.

## Validation performed

The model matches all 612 reachable states, 252 initial states, 600 decision
states, 1,944 state-action pairs and 2,280 outcomes, including probabilities and
rewards. The initial pool was translated from the actual v3.3.6 C/Python exports.
Three protocol tests pass. With Gymnasium 1.2.3 / Python 3.13 on Linux, seed 42
stopped on REWARD_AND_GREEDY_STABILITY at 2,101 episodes and 51,448 interactions;
its 25,000 evaluation episodes all reached Goal. Fixed-budget mode stopped
at exactly 53,922 interactions. These are verification runs, not Mac timings.
