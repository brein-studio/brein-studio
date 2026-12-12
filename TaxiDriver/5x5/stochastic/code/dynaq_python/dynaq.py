"""Standalone Dyna-Q training on a certified BRein graph (standard library).

train() accepts the training_config.json mapping plus optional CLI overrides.
Action IDs globally identify state-action pairs. Counts are Python integers
within the uint64 exchange domain. Planning steps fit a nonnegative int64,
and the episode horizon fits the host C unsigned long.
"""
import argparse
import csv
import json
import math
import re
import struct
import time
from collections import Counter, deque
from pathlib import Path

from environment import DEFAULT_METADATA, Environment
from rng import MASK64, Random64

INT64_MAX = MASK64 >> 1
ULONG_MAX = (1 << (8 * struct.calcsize('@L'))) - 1
REWARD_BITS = struct.Struct('>d')


def integer(name, value, low, high):
    if isinstance(value, str):
        pattern = r'[+-]?[0-9]+' if low < 0 else r'[+]?[0-9]+'
        if not re.fullmatch(pattern, value):
            raise ValueError(f'Invalid integer for {name}: {value!r}')
        value = int(value)
    if type(value) is not int or not low <= value <= high:
        raise ValueError(f'{name} must be an integer in [{low}, {high}]')
    return value


def number(params, name, low=-math.inf, high=math.inf):
    raw = params[name]
    if isinstance(raw, bool):
        raise ValueError(f'Invalid {name}')
    value = float(raw)
    if not math.isfinite(value) or not low <= value <= high:
        raise ValueError(f'Invalid {name}: {value}')
    return value


def boolean(params, name):
    value = params[name]
    if value not in ('true', 'false'):
        raise ValueError(f'Invalid {name}: {value!r}')
    return value == 'true'


def sample_rank(rng, bound):
    """Random64.next() permutes 1..MASK64. Reduce only complete rank intervals."""
    if not 1 <= bound <= MASK64:
        raise ValueError('Invalid empirical sampling bound')
    last = MASK64 - MASK64 % bound
    while True:
        draw = rng.next()
        if draw <= last:
            return (draw - 1) % bound


class Histogram:
    def __init__(self):
        self.counts = Counter()
        self.total = 0

    def observe(self, destination, reward, terminal):
        if self.total == MASK64:
            raise OverflowError('Empirical count exceeds uint64')
        self.counts[destination, REWARD_BITS.pack(reward), terminal] += 1
        self.total += 1

    def at_rank(self, rank):
        if not 0 <= rank < self.total:
            raise IndexError('Empirical outcome rank out of range')
        for (destination, bits, terminal), count in self.counts.items():
            if rank < count:
                return destination, REWARD_BITS.unpack(bits)[0], terminal
            rank -= count
        raise RuntimeError('Inconsistent empirical histogram')


class EmpiricalModel:
    def __init__(self):
        self.by_action = {}
        self.observed = []

    def observe(self, action, destination, reward, terminal):
        if action not in self.by_action:
            self.by_action[action] = Histogram()
            self.observed.append(action)
        self.by_action[action].observe(destination, reward, terminal)

    def sample(self, rng):
        action = self.observed[sample_rank(rng, len(self.observed))]
        histogram = self.by_action[action]
        return action, histogram.at_rank(sample_rank(rng, histogram.total))


def winners(actions, q):
    best = max(q[a] for a in actions)
    return tuple(a for a in actions if q[a] == best)


def choose_action(actions, q, rng, epsilon):
    candidates = actions if rng.uniform() < epsilon else winners(actions, q)
    return candidates[rng.index(len(candidates))]


def td_update(q, action, experience, enabled_actions, alpha, gamma):
    destination, reward, terminal = experience
    future = 0.0 if terminal else max(q[a] for a in enabled_actions(destination))
    updated = q[action] + alpha * (reward + gamma * future - q[action])
    if not math.isfinite(updated):
        raise ValueError('Non-finite Dyna-Q value')
    q[action] = updated


def plan(model, steps, rng, q, enabled_actions, alpha, gamma):
    for _ in range(steps):
        action, experience = model.sample(rng)
        td_update(q, action, experience, enabled_actions, alpha, gamma)


def checkpoint(written, q, enabled_actions):
    return {state: winners(enabled_actions(state), q) for state in written}


def stable_rewards(recent, completed):
    if completed < 100 or not all(goal for _, goal in recent):
        return False
    mean = sum(reward for reward, _ in recent) / len(recent)
    if abs(mean) < 1e-9:
        return False
    variance = 0.0
    for reward, _ in recent:
        deviation = reward - mean
        variance += deviation * deviation
    return math.sqrt(variance / len(recent)) / abs(mean) < 0.01


def save_q(path, env, q):
    with open(path, 'x', encoding='utf-8', newline='') as stream:
        stream.write('# graph_sha256=' + env.data['graph_sha256'] + '\n')
        rows = csv.writer(stream)
        rows.writerow(('state', 'action', 'q_value', 'greedy'))
        for state in range(len(env.states)):
            actions = env.enabled_actions(state)
            if actions:
                greedy = set(winners(actions, q))
                rows.writerows((state, a, q[a], int(a in greedy)) for a in actions)


def train(config, metadata=DEFAULT_METADATA, *, episodes=None, steps=None, interactions=None,
          planning_steps=None, seed=None, no_convergence=False, q_output=None):
    """Retrain from Q0 and return (Q by ActionId, JSON-compatible run summary)."""
    if config['algorithm'] != 'DYNA_Q':
        raise ValueError('Expected a DYNA_Q training configuration')
    p = config['parameters']
    episodes = integer('episodes', p['maxEpisodes'] if episodes is None else episodes, 1, MASK64)
    horizon = integer('steps', p['stepsPerEpisode'] if steps is None else steps, 1, ULONG_MAX)
    budget = integer('interactions', p['transitionBudget'] if interactions is None else interactions, 1, MASK64)
    planning = integer('planningSteps', p['planningSteps'] if planning_steps is None else planning_steps, 0, INT64_MAX)
    if seed is None:
        seed = integer('effective_seed_unsigned', config['effective_seed_unsigned'], 0, MASK64)
    else:
        seed = integer('seed', seed, -1 - INT64_MAX, MASK64) & MASK64
    alpha = number(p, 'alpha', 0, 1)
    gamma = number(p, 'gamma', 0, 1)
    epsilon0 = number(p, 'epsilon', 0, 1)
    floor = number(p, 'epsilonMin', 0, 1)
    rate = number(p, 'epsilonDecayRate', 0)
    initial_q = number(p, 'initialQ')
    decay = boolean(p, 'epsilonDecay')
    convergence = boolean(p, 'convergenceEnabled') and not no_convergence
    guard = boolean(p, 'policyStabilityRequired')
    mode = p['initialMode']
    if mode not in ('FIXED', 'RANDOM', 'ROUND_ROBIN'):
        raise ValueError('Unknown initial-state mode')

    env = Environment(metadata, seed=seed ^ 0x5DEECE66D, max_steps=horizon)
    if not all(env.data[k] is True for k in ('transition_graph_closed', 'proB_exploration_certified_complete')):
        raise ValueError('Training requires a certified complete graph')
    starts = config['initial_indices']
    if not isinstance(starts, (list, tuple)) or not starts or any(
            type(i) is not int or not 0 <= i < len(env.initial_states) for i in starts):
        raise ValueError('Invalid training initial indices')
    rng = Random64(seed)
    start_rng = Random64(seed ^ 0x49A1B2C3D4E5)
    q = [initial_q] * len(env.actions)
    model = EmpiricalModel()
    written = set()
    recent = deque(maxlen=20)
    previous = None
    matching = real = simulated = 0
    counts = dict(GOAL=0, DEADLOCK=0, STEP_LIMIT=0, TRANSITION_BUDGET=0)
    reason = 'EPISODE_LIMIT'
    start_time = time.perf_counter()
    for ep in range(episodes):
        index = 0
        if mode == 'RANDOM':
            index = start_rng.index(len(starts))
        elif mode == 'ROUND_ROBIN':
            index = ep % len(starts)
        state, info = env.reset(initial=starts[index])
        epsilon = floor + (epsilon0 - floor) * math.exp(-rate * ep) if decay else epsilon0
        total = 0.0
        while info['status'] == 'OK' and real < budget:
            if simulated + planning > MASK64:
                raise OverflowError('Planning update count exceeds uint64')
            action = choose_action(info['enabled_actions'], q, rng, epsilon)
            destination, reward, terminal, _, info = env.step(action)
            experience = (destination, reward, terminal)
            td_update(q, action, experience, env.enabled_actions, alpha, gamma)
            written.add(state)
            real += 1
            total += reward
            model.observe(action, *experience)
            plan(model, planning, rng, q, env.enabled_actions, alpha, gamma)
            simulated += planning
            state = destination

        status = 'TRANSITION_BUDGET' if info['status'] == 'OK' else info['status']
        counts[status] += 1
        recent.append((total, status == 'GOAL'))
        if convergence and ep % 100 == 0:
            if guard:
                current = checkpoint(written, q, env.enabled_actions)
                matching = matching + 1 if current and current == previous else 0
                previous = current
            if (not guard or matching >= 2) and stable_rewards(recent, ep + 1):
                reason = 'REWARD_AND_GREEDY_STABILITY' if guard else 'REWARD_STABILITY'
                break
        if real == budget:
            reason = 'TRANSITION_BUDGET'
            break
    summary = dict(episodes=ep + 1, interactions=real, planning_updates=simulated,
                   observed_pairs=len(model.observed), outcomes=counts, stop=reason,
                   training_seconds=time.perf_counter() - start_time)
    if q_output is not None:
        save_q(q_output, env, q)
    return q, summary


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    for option in ('episodes', 'steps', 'interactions', 'planning-steps', 'seed'):
        parser.add_argument('--' + option, metavar='N')
    parser.add_argument('--no-convergence', action='store_true')
    parser.add_argument('--q-output', metavar='FILE')
    args = parser.parse_args()
    try:
        config = json.loads(Path(__file__).with_name('training_config.json').read_text(encoding='utf-8'))
        _, summary = train(config, **vars(args))
    except (OSError, KeyError, TypeError, ValueError, OverflowError) as error:
        parser.error(str(error))
    print(json.dumps(summary))


if __name__ == '__main__':
    main()
