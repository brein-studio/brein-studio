# TaxiDriver — A BRein Studio case study

TaxiDriver is a grid-based case study for discovering and using [BRein Studio](https://brein-studio.github.io), a tool for specification-driven reinforcement learning. It illustrates how a formal specification written in classical B can serve as an executable learning environment, with state-space exploration, reward-based learning and graphical visualization.

The case study provides **12 ready-to-use models**, combining three grid sizes, two movement semantics and two initialization modes. Users can start with a small deterministic environment and progressively introduce stochastic behavior, multiple initial states and larger state spaces.

## 1. The taxi problem

A taxi moves on a rectangular grid containing four designated locations and a set of danger cells. Its mission is to pick up a passenger at one of the four locations and deliver the passenger to another location.

The taxi can move north, south, east or west, pick up the passenger when it reaches the pickup location, and drop off the passenger when it reaches the destination. The taxi cannot move outside the grid. A successful drop-off completes the mission.

The following diagram illustrates the initial configuration of the 5 × 5 SingleInit models. Coordinates start at zero, and the vertical coordinate increases northwards.

```text
          x=0    x=1    x=2    x=3    x=4
        +------+------+------+------+------+
    y=4 | L1/P |      |  !   |      | L2/D |
        +------+------+------+------+------+
    y=3 |      |      |      |      |      |
        +------+------+------+------+------+
    y=2 |      |  !   |  !   |      |      |
        +------+------+------+------+------+
    y=1 |      |      |      |      |      |
        +------+------+------+------+------+
    y=0 | L3/T |      |  !   |  L4  |      |
        +------+------+------+------+------+
```

`L1`–`L4`: designated locations; `P`: passenger; `D`: destination; `T`: taxi; `!`: danger cell.

The supplied VisB visualization displays the current taxi position, passenger, destination and danger cells while interacting with the model in BRein Studio.

## 2. Available model variants

### Grid sizes

| Grid | Cells | Danger cells | Non-danger cells |
| --- | ---: | ---: | ---: |
| 5 × 5 | 25 | 4 | 21 |
| 10 × 10 | 100 | 16 | 84 |
| 30 × 30 | 900 | 144 | 756 |

All grid sizes use the same taxi problem and operations, with different coordinates and danger-cell layouts.

### Movement semantics: FullSafety vs. Stochastic

| | FullSafety | Stochastic |
| --- | --- | --- |
| Entering a danger cell | Forbidden | Allowed |
| Moving from a non-danger cell | Deterministic | Deterministic |
| Moving from a danger cell | Not applicable | May be blocked |
| Safety mechanism | B invariant and operation preconditions | Probabilistic blocking and negative reward |
| SimB profile | Not required | Provided |

**FullSafety.** The B invariant explicitly excludes taxi positions in `Danger`. Each movement operation also requires its target cell to be outside `Danger`. Consequently, the taxi cannot enter danger cells through any enabled operation, regardless of the learned policy. This is a safety property of the specified model.

**Stochastic.** Danger cells are accessible. When the taxi attempts a geometrically valid move from a danger cell, it either stays in place with probability 0.8 (`blocked = TRUE`) or moves to the adjacent cell with probability 0.2 (`blocked = FALSE`). From a non-danger cell, only the successful outcome is enabled. Entering a danger cell is not itself penalized beyond the ordinary movement reward.

The B machine specifies the possible outcomes through the Boolean parameter `blocked`; the accompanying SimB profile assigns their probabilities. This separation illustrates the distinction between nondeterministic behavior in a formal model and probabilistic behavior in a learning environment.

### Initialization: SingleInit vs. MultiInit

- **SingleInit:** the taxi starts at `(0,0)`, the passenger waits at location 1, and the destination is location 2. The taxi is empty and the mission is not yet completed.
- **MultiInit:** the taxi may start on any non-danger cell, and the passenger and destination may be any two distinct designated locations. The taxi is initially empty and the mission is not yet completed.

Both movement semantics use the same initial conditions for a given grid and initialization mode. In particular, even the stochastic models start outside danger cells. Every SingleInit initial state is included in the corresponding MultiInit model.

With four designated locations, there are 12 ordered pickup–destination pairs. Thus, for a grid with `N` cells and `D` danger cells, the MultiInit models have `12 × (N − D)` admissible initial states.

## 3. Formal specification and learning environment

The classical B machines define the environment through the following state variables:

| Variable | Meaning |
| --- | --- |
| `taxiX`, `taxiY` | Current taxi coordinates |
| `passengerLoc` | Passenger's original pickup location (1–4) |
| `destination` | Delivery location (1–4) |
| `passengerInTaxi` | Whether the passenger is currently in the taxi (0 or 1) |
| `delivered` | Whether the mission has been completed (0 or 1) |

The machine operations define the admissible actions and return an embedded reward through their output parameter `reward`.

| Operation | Enabling condition (in addition to an unfinished mission) | Reward |
| --- | --- | ---: |
| `north`, `south`, `east`, `west` | Movement within the grid; target must also be outside `Danger` in FullSafety | −1 on success |
| Blocked movement (Stochastic only) | A geometrically valid movement attempted from a danger cell | −10 |
| `pickup` | Taxi is at `passengerLoc` and is empty | −1 |
| `dropoff` | Taxi carries the passenger and is at `destination` | +1000 |

The training goal in every supplied BRein Studio profile is the B predicate:

```b
 delivered = 1
```

After a successful drop-off, all operations are disabled, making the resulting state terminal. The learning objective is to complete the mission while limiting movement costs and, in the stochastic variants, the cost of blocked movements. The exact preference among policies also depends on the selected learning algorithm and its settings, including the discount factor.

## 4. Repository organization

```text
TaxiDriver/
├── README.md
├── 5x5/
│   ├── full_safety/
│   └── stochastic/
├── 10x10/
│   ├── full_safety/
│   └── stochastic/
└── 30x30/
    ├── full_safety/
    └── stochastic/
```

Each of the six model directories contains a `SingleInit` and a `MultiInit` variant. Their filenames follow the pattern `TaxiDriver_<size>_<semantics>_<init>`, where `<semantics>` is `FullSafety` or `Stochastic`.

| File extension | Purpose |
| --- | --- |
| `.mch` | Classical B machine: state, invariant, initialization, operations and rewards. |
| `.brein.properties` | BRein Studio configuration: model references, goal, reward mode and algorithm settings. |
| `.visb.json` | VisB bindings between the B model variables and the SVG visualization. |
| `.svg` | Dynamic graphical representation of the taxi environment. |
| `.simb.json` | SimB probability profile for stochastic movement; supplied only for Stochastic models. |

Keep the files belonging to a model together so that the relative references in the supplied profiles remain valid.

## 5. Getting started with BRein Studio

1. Download and install BRein Studio from the [GitHub Releases page](https://github.com/brein-studio/brein-studio/releases).
2. Download or clone this repository. Open BRein Studio and load a TaxiDriver model with its corresponding `.brein.properties` configuration.
3. For a first example, use the [5 × 5 FullSafety SingleInit configuration](5x5/full_safety/TaxiDriver_5x5_FullSafety_SingleInit.brein.properties) and its [B machine](5x5/full_safety/TaxiDriver_5x5_FullSafety_SingleInit.mch). This small, deterministic environment is easy to explore.
4. Check the goal (`delivered = 1`), embedded reward (`reward`) and associated VisB visualization. Explore the reachable state space or interact with the model to understand its operations.
5. Select a learning algorithm, review its parameters and start learning. Inspect the resulting policy and use the visualization to observe the taxi as it executes its actions.
6. Next, try the [5 × 5 Stochastic SingleInit configuration](5x5/stochastic/TaxiDriver_5x5_Stochastic_SingleInit.brein.properties) with its associated [SimB profile](5x5/stochastic/TaxiDriver_5x5_Stochastic_SingleInit.simb.json). Observe how the same mission changes when danger cells can be entered and movements can be blocked.

The configurations provide starting settings rather than prescribing a particular algorithm. Users can adapt the learning parameters, including the discount factor, exploration rate, episode budget and step limit, as appropriate for the selected algorithm and model.

## 6. State-space sizes

The following numbers characterize the supplied B models and can help users select an example suited to their exploration and learning needs.

| Grid | Semantics | Initialization | Initial states | Reachable states | Terminal states | Transitions |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| 5 × 5 | FullSafety | SingleInit | 1 | 43 | 1 | 110 |
| 5 × 5 | FullSafety | MultiInit | 252 | 516 | 12 | 1,320 |
| 5 × 5 | Stochastic | SingleInit | 1 | 51 | 1 | 190 |
| 5 × 5 | Stochastic | MultiInit | 252 | 612 | 12 | 2,280 |
| 10 × 10 | FullSafety | SingleInit | 1 | 169 | 1 | 506 |
| 10 × 10 | FullSafety | MultiInit | 1,008 | 2,028 | 12 | 6,072 |
| 10 × 10 | Stochastic | SingleInit | 1 | 201 | 1 | 842 |
| 10 × 10 | Stochastic | MultiInit | 1,008 | 2,412 | 12 | 10,104 |
| 30 × 30 | FullSafety | SingleInit | 1 | 1,513 | 1 | 4,970 |
| 30 × 30 | FullSafety | MultiInit | 9,072 | 18,156 | 12 | 59,640 |
| 30 × 30 | Stochastic | SingleInit | 1 | 1,801 | 1 | 8,090 |
| 30 × 30 | Stochastic | MultiInit | 9,072 | 21,612 | 12 | 97,080 |

**Counting convention:** reachable states exclude the ProB root pseudo-state. Transitions exclude initialization and count distinct enabled operation outcomes, including blocked movement self-loops in Stochastic models. The table describes complete reachable state spaces, not a partially explored graph.

The supplied models set ProB's `MAX_INITIALISATIONS` preference to 1 for SingleInit, 1,000 for 5 × 5 MultiInit and 10,000 for the other MultiInit models. These limits are sufficient for the admissible initial states listed above.

## 7. Suggested activities

- **Model animation:** manually move the taxi, pick up the passenger and deliver it using the 5 × 5 FullSafety model. Observe the enabled operations and the graphical state.
- **Safety by specification:** compare the two movement semantics and inspect the FullSafety invariant and movement preconditions. Observe that a learned policy cannot select a forbidden move among enabled actions.
- **Stochastic behavior:** inspect the `blocked` parameter and the SimB profile, then observe repeated movement attempts from a danger cell.
- **Algorithm exploration:** try different available algorithms and parameter settings on the same model, and inspect the policies obtained.
- **Multiple initial states:** switch from SingleInit to MultiInit and study how the policy behaves for different taxi positions and pickup–destination pairs.
- **Larger models:** move from 5 × 5 to 10 × 10 and 30 × 30 to explore increasingly large state spaces.

## Further information

- [BRein Studio website](https://brein-studio.github.io)
- [BRein Studio repository](https://github.com/brein-studio/brein-studio)
- [Download BRein Studio](https://github.com/brein-studio/brein-studio/releases)
