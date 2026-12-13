# Puzzle8 — A BRein Studio case study

Puzzle8 is a classical sliding-tile puzzle for discovering and using [BRein Studio](https://brein-studio.github.io), a tool for specification-driven reinforcement learning. It illustrates how a formal specification written in classical B can serve as an executable learning environment, with state-space exploration, reward-based learning, policy computation and graphical visualization.

The case study provides a deterministic environment with **181,440 reachable states and 483,840 transitions**. It also illustrates how a policy computed over the complete state space can be exported and executed independently of BRein Studio and ProB.

## 1. The puzzle problem

The 8-puzzle consists of eight numbered tiles and one empty cell arranged on a 3 × 3 board. A tile adjacent to the empty cell can be moved into it. The objective is to arrange the tiles in numerical order, with the empty cell in the bottom-right corner.

The following diagram illustrates an example starting configuration and the target configuration.

```text
  Example configuration       Goal configuration
  +---+---+---+               +---+---+---+
  | 1 | 2 | 4 |               | 1 | 2 | 3 |
  +---+---+---+               +---+---+---+
  | 6 | 5 | 8 |               | 4 | 5 | 6 |
  +---+---+---+               +---+---+---+
  | 3 | 7 |   |               | 7 | 8 |   |
  +---+---+---+               +---+---+---+
```

Only horizontal and vertical moves are allowed. Each move exchanges a tile with the empty cell. The supplied VisB visualization displays the current board while interacting with the model in BRein Studio.

## 2. Formal specification and learning environment

The classical B machine represents the board using the state variable `board`, which maps the nine cell positions to the values 0–8. The value 0 represents the empty cell. Positions are numbered from 1 to 9, from left to right and top to bottom.

The invariant ensures that each tile and the empty cell occur exactly once. The operation `Move(tile)` allows a tile adjacent to the empty cell to be moved into it. The outcome of each enabled move is deterministic, so no SimB profile is required.

The target configuration is characterized by the B predicate:

```b
board = (id(1..8) \/ {9 |-> 0})
```

The machine starts in the solved configuration. This initialization allows the exploration of all configurations reachable through legal moves. Although moves remain enabled in the solved configuration, BRein Studio treats it as terminal for learning when the corresponding GOAL is configured.

For shortest-path resolution, use a reward of −1 for every move. With a discount factor strictly between 0 and 1, an optimal policy for this deterministic environment minimizes the number of moves required to reach the GOAL.

Unlike episodic learning restricted to the supplied initial state, dynamic programming can compute a policy over the complete reachable state space, including every scrambled configuration.

## 3. State-space size

| Indicator | Count |
| --- | ---: |
| Initial states | 1 |
| Reachable states | 181,440 |
| Concrete transitions | 483,840 |
| GOAL states | 1 |
| Nonterminal states | 181,439 |
| Transitions available to the learning policy before termination | 483,838 |
| Maximum shortest-path distance to the GOAL | 31 moves |

**Counting convention:** reachable states exclude the ProB root pseudo-state, and transitions exclude initialization. The complete B graph includes two moves from the solved configuration, which are excluded from the terminal-aware MDP used for learning.

Of the 9! possible arrangements of the eight tiles and the empty cell, exactly half are reachable from the supplied initial configuration. The remaining arrangements cannot be solved through legal moves.

## 4. Repository organization

| File or directory | Purpose |
| --- | --- |
| `Puzzle8.mch` | Classical B specification of the puzzle. |
| `Puzzle8.brein.properties` | BRein Studio configuration, including the GOAL, reward mode and algorithm settings. |
| VisB `.visb.json` and `.svg` files | Graphical representation of the current board. |
| `code_c.zip` (if supplied) | Archive containing a generated standalone C environment and policy executor. |

Keep the machine, configuration and visualization files together so that their relative references remain valid.

## 5. Getting started with BRein Studio

1. Download and install BRein Studio from the [GitHub Releases page](https://github.com/brein-studio/brein-studio/releases).
2. Download or clone this repository and open `Puzzle8.mch` with its corresponding configuration.
3. Check the GOAL, the associated VisB visualization and the reward of −1 per move.
4. Explore the complete reachable state space.
5. Select a dynamic programming algorithm, such as Modified Policy Iteration (MPI) or Value Iteration (VI), review its settings and compute a policy.
6. Use **Random state** in the Variables panel to select an already explored configuration. If the selected state is the GOAL, select another one.
7. Execute the computed policy from the selected state and observe how the tiles move towards the solution.

A discount factor of 0.95 is a suitable starting setting. There is no need to change the B initialization or compute a new policy for each scrambled configuration.

## 6. Standalone C execution

BRein Studio can generate a standalone C environment together with the computed policy. The generated executor does not require Java, ProB or BRein Studio at runtime.

Generate the C export in BRein Studio or extract the supplied `code_c.zip` archive, if available. Open a terminal in the extracted or generated directory containing the `Makefile` and run:

```bash
make
./brein_agent --help
```

To solve the puzzle from a randomly selected nonterminal state and display the board after each move:

```bash
./brein_agent --random-state --verbose --seed 42
```

To select a different random configuration on each invocation:

```bash
./brein_agent --random-state --verbose --seed $(date +%s)
```

A particular configuration can also be inspected and solved using its local state identifier:

```bash
./brein_agent --show-state 157067
./brein_agent --state 157067 --verbose
```

State identifiers are local to an export and may differ between exports.

To benchmark the execution of the policy over 10,000 random nonterminal configurations in a single process:

```bash
./brein_agent --benchmark 10000 --seed 42
```

The benchmark reports aggregate execution results without displaying individual trajectories. The exported policy is applied directly; no new learning or path search is performed at runtime.

By default, the executor starts from the B machine's initial state, which is already the GOAL. Use `--random-state` or `--state` to solve a scrambled configuration.

## 7. Suggested activities

- **Model animation:** manually move tiles and inspect the operation preconditions and the board invariant.
- **State-space exploration:** explore the complete graph and inspect its state and transition counts.
- **Policy computation:** compare VI, PI and MPI on the same environment and inspect the resulting policies.
- **Reward design:** compare a cost of −1 per move with a positive reward based on the number of correctly placed tiles. Observe how the reward definition affects the preference for reaching the GOAL.
- **Resolution from arbitrary states:** select different reachable configurations and execute the same computed policy without retraining.
- **Standalone execution:** export a policy in C and solve the puzzle without ProB or BRein Studio.
- **Performance evaluation:** benchmark repeated resolutions and distinguish the offline cost of policy computation from the runtime cost of policy execution.

## Further information

- [BRein Studio website](https://brein-studio.github.io)
- [BRein Studio repository](https://github.com/brein-studio/brein-studio)
- [Download BRein Studio](https://github.com/brein-studio/brein-studio/releases)
