# Energy Management — A BRein Studio case study

Energy Management illustrates the use of [BRein Studio](https://brein-studio.github.io/) for specification-driven decision-making under uncertainty. The objective is to reduce the electricity cost of a household equipped with solar panels and a battery, while respecting the physical constraints of the storage system.

Unlike a task with a terminal goal, energy management is a continuing optimization problem: the controller operates hour after hour, across successive days.

## 1. Energy management problem

The environment models a repeating day divided into 24 one-hour time slots. Electricity demand, solar production and grid tariffs vary throughout the day. The tariff is known, whereas actual demand and solar production may differ from their nominal values.

![Nominal daily profiles of demand, solar production and electricity tariff](energy_daily_profiles.svg)

*Figure 1. Nominal daily profiles of the energy management environment. Time slot 1 starts at midnight. Energy is expressed in kWh per slot, and tariffs in abstract cost units (CU) per kWh. These illustrative profiles are model inputs, not measured data or learning results.*

At each time slot, the controller observes the current demand, solar production and battery level. It selects a signed energy transfer `delta`:

| Action | Decision |
| --- | --- |
| `delta_-2` | Discharge 2 kWh |
| `delta_-1` | Discharge 1 kWh |
| `delta_0` | Leave the battery unchanged |
| `delta_1` | Charge 1 kWh |
| `delta_2` | Charge 2 kWh |

A useful strategy may charge the battery when electricity is inexpensive or solar energy is available, and discharge it when grid electricity is expensive. The controller must balance immediate savings against future energy needs and battery wear.

## 2. Formal specification

The classical B machine `EnergyManagement.mch` defines the state variables `time_slot`, `battery_level`, `demand`, `solar` and `reward`.

| Parameter | Value |
| --- | --- |
| Time slots per day | 24 |
| Battery capacity | 6 kWh |
| Maximum charge or discharge per slot | 2 kWh |
| Initial battery levels | 0, 3 or 6 kWh |
| Battery efficiency | 100% (idealized) |
| Wear cost | 1 CU per kWh charged or discharged |
| Grid tariff | 1–4 CU/kWh |

The invariant bounds the battery level and the realized energy values. The precondition of `manage_slot` enables only transfers compatible with the battery capacity and disallows discharges that would result in electricity exports. Zero transfer is always enabled. The grid supplies any residual demand, and unused solar production is curtailed. No outages or battery degradation dynamics are modeled.

The initialization chooses a battery level and demand and solar levels for the first time slot. The initial reward is zero. At the end of slot 24, the time advances to slot 1 without resetting the battery. Thus, the model has no terminal GOAL.

The formal model specifies admissible system behavior; its invariant preservation can be checked with ProB. The controller selects only enabled actions. Safety claims concern the constraints represented by this model, not an actual physical installation.

## 3. Stochastic environment with SimB

The operation `manage_slot(delta, next_demand_level, next_solar_level)` distinguishes the controller's decision (`delta`) from the uncertain environmental outcome (the two next-slot levels).

The demand and solar production each have three levels: `low`, `normal` and `high`. The realized demand is its nominal value plus an offset of −1, 0 or +1 kWh. Solar production uses the same offsets when its nominal value is positive, and is zero otherwise.

The supplied SimB profile assigns the following marginal probabilities:

| Level | Demand | Solar production |
| --- | ---: | ---: |
| Low | 0.20 | 0.25 |
| Normal | 0.60 | 0.50 |
| High | 0.20 | 0.25 |

Demand and solar levels are sampled independently in the profile. For every enabled transfer, the nine concrete parameter combinations have these joint probabilities:

| Demand / Solar | Low | Normal | High |
| --- | ---: | ---: | ---: |
| Low | 0.05 | 0.10 | 0.05 |
| Normal | 0.15 | 0.30 | 0.15 |
| High | 0.05 | 0.10 | 0.05 |

The probability distribution is the same at each time slot; the nominal profiles provide the time-dependent energy values. At night, different solar outcomes can lead to the same successor valuation. The five logical actions remain distinct, and the nine outcomes of each enabled action are grouped by SimB rather than exposed as independent decisions to the controller. These probabilities are illustrative modeling assumptions.

## 4. Reward and decision policies

For current demand `demand`, solar generation `solar` and chosen transfer `delta`, the electricity purchased from the grid is:

```
grid_purchase = max(0, demand + delta - solar)
```

The reward for the completed time slot is:

```
reward = -(TARIFF(time_slot) * grid_purchase
           + WEAR_COST_PER_KWH * abs(delta))
```

The reward is the negative of the grid electricity cost and the battery wear cost. It is stored in the destination state and read by BRein Studio using the `ONCE_AND_FOR_ALL` reward mode.

With a discount factor less than one, maximizing the discounted return minimizes the expected discounted cost. Modified Policy Iteration (MPI) computes a reference policy using the complete stochastic model. Q-learning can learn a policy through sampled interactions without requiring the transition probabilities as algorithm inputs. Neither approach needs a terminal goal; training and policy execution can be bounded by a step budget.

The supplied profile selects MPI with the following settings:

| Setting | Value |
| --- | --- |
| Discount factor (gamma) | 0.95 |
| Evaluation sweeps | 10 |
| Tolerance (theta) | 0.0001 |
| Maximum iterations | 100 |
| Initial value | 0 |
| Reward mode | `ONCE_AND_FOR_ALL` |
| Reward name | `reward` |
| GOAL predicate | `1 = 0` (always false) |

## 5. Getting started with BRein Studio

1. Download and install BRein Studio from the [GitHub Releases page](https://github.com/brein-studio/brein-studio/releases).
2. Open `EnergyManagement.mch`. Keep the companion configuration, SimB profile and VisB files in their supplied relative locations.
3. Check that the reward is `reward`, the GOAL predicate is always false, and the SimB profile is loaded. Inspect enabled actions and their outcomes to confirm the stochastic grouping.
4. Check the B model with ProB and explore its complete reachable state space.
5. Select MPI and compute a policy using the supplied configuration. Review its convergence information.
6. Execute the resulting policy over a chosen number of time slots and observe the energy-management decisions in VisB. The simulation continues across midnight; it does not stop at the end of a day.
7. Optionally select Q-learning and compare the learned policy with the MPI reference using the same discount factor. For a continuing task, use an explicit training budget rather than relying on goal-reaching termination.

The interactive VisB view displays the current time slot, observed demand and solar production, current tariff, battery level, and the reward associated with the previous slot. It overlays observed energy values on the nominal daily profiles.

## 6. Suggested experiments

Compare the policy computed with MPI, a policy learned with Q-learning, and the baseline that always leaves the battery unchanged (`delta_0`). Run each policy from comparable initial states over multiple complete days (for example, 2,400 time slots for 100 days). For stochastic comparisons, use common exogenous demand and solar realizations where possible, and repeat the experiment across seeds.

Report the mean daily cost, including battery wear, and optionally separate grid purchases from battery usage. Compare policies at the same discount factor when assessing discounted optimality; mean daily cost is a distinct empirical performance measure. No savings or convergence results are asserted by this example package.

The case study can also be used to explore BRein Studio's C and Python export facilities after a complete graph and policy have been computed. Generated executors are not included in this archive.

## 7. Repository organization

| File or directory | Purpose |
| --- | --- |
| `EnergyManagement.mch` | Classical B specification. |
| `EnergyManagement.brein.properties` | Reward, GOAL, algorithm and companion-file configuration. |
| `EnergyManagement.simb.json` | SimB stochastic action and outcome profile. |
| `visb/view.visb.json` | Bindings between B expressions and SVG elements. |
| `visb/view.svg` | Interactive graphical representation of the current energy state. |
| `energy_daily_profiles.svg` | Vector figure of the nominal daily profiles. |
| `energy_daily_profiles.png` | High-resolution raster version of the same figure. |

The model is deliberately small and idealized. Its purpose is to demonstrate the integrated workflow from a formal specification to stochastic decision-making and policy execution, rather than to provide a calibrated model of a real energy installation.
