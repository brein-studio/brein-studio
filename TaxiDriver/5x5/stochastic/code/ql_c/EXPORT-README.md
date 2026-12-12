# BRein Studio standalone export — 3.3.6

`metadata.json` describes the graph, local IDs, policy and learning export status.
The graph and policy formats are unchanged. Only BOTH exports a training algorithm.
Q-learning and SARSA use the selected policy's last training snapshot, not the current UI fields.
For other algorithms, the environment and learned policy remain available, but training
export is **not yet implemented**. Environment-only exports contain no learner.

## Run standalone training (BOTH)

The standalone SARSA trainer uses the saved training configuration and is
generated only if the exported graph is closed and certified complete. A partial
export can provide the graph and policy for replay without generating a new
SARSA trainer.

C: `make`, then `./qlearning --q-output learned_q.csv` or `./sarsa --q-output learned_q.csv`.
Python: `python3 qlearning.py --q-output learned_q.csv` or `python3 sarsa.py --q-output learned_q.csv`
(standard library only).
Omit `--q-output` to train without writing a CSV. `--help` lists optional overrides
for episode cap, seed, step cap, transition budget and disabling convergence.
A fixed-interaction experiment can use `--interactions 53922 --no-convergence`
with a sufficiently large episode cap. The default runs from scratch with the saved
alpha, gamma, initial Q, epsilon schedule, initial sampling mode, original ProB initial
order, episode/step caps, transition budget and reward/greedy stability settings.
The JSON records the original run's observed effort (not used as an extra cap).
A training run without an explicit seed uses the export dialog seed as a fallback.
For C, settings are compiled from `training_config.h`; the JSON is provenance.
For Python, settings are read from `training_config.json`.
Both learners require a certified complete graph. Independent RNG implementations
and action ordering mean trajectories and actual stopping times need not match Java.
SARSA uses the selected next action's Q-value and executes that same action if
the episode continues. A nonterminal step or interaction limit retains the
bootstrap, but the selected action is discarded at reset. GOAL and deadlock
have zero bootstrap.
Training outputs counts, stop reason and learning time. Both timers measure elapsed wall time of the training loop; the preparation and CSV export are excluded. Compare only under a controlled benchmark protocol.

## Replay / deployment

C: `make`, then `./brein_agent --help` (BOTH or environment-only with replay tools).
`./brein_agent --auto --verbose` replays the original policy in BOTH.
`./brein_agent --policy learned_q.csv --auto --verbose` replays an external Q-table.
Python: `python3 run_policy.py` (BOTH), or `python3 run_policy.py --policy learned_q.csv`.
These are distinct from training. No Java, ProB or SimB runtime is needed.
Policy-only exports provide `libpolicy.a`/`policy.h` or `policy.py`; environment-only
provides `libenvironment.a`/`environment.h` or `environment.py` and `gym_env.py`.
Gymnasium is optional and requires action masking. State/action IDs are local to the
graph. Fingerprinted Q-table CSVs include initial-Q fallback for all unvisited actions,
not a claim that those actions were learned. Unknown destinations remain errors.
A graph certificate is relative to the ProB configuration and exported scope.

Learning export status: Q_LEARNING
