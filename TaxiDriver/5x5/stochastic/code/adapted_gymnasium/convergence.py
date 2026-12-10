"""Stopping rule shared with BRein Studio 3.3.6 Q-learning exports."""
import math
from collections import deque

CHECK_INTERVAL = 100
WINDOW = 20
MIN_EPISODES = 100
THRESHOLD = .01
MATCHING_INTERVALS = 2


def greedy(q, s, valid):
    best = max(q[s][a] for a in valid)
    return tuple(a for a in valid if q[s][a] == best)


class Stability:
    def __init__(self):
        self.recent = deque(maxlen=WINDOW)
        self.previous = None
        self.matching = 0

    def record(self, reward, goal):
        self.recent.append((reward, goal))

    def checkpoint(self, episodes, q, known, actions):
        current = {s: greedy(q, s, actions[s]) for s in known if actions[s]}
        self.matching = self.matching + 1 if current and current == self.previous else 0
        old = self.previous or {}
        common = old.keys() & current.keys()
        changed = sum(old[s] != current[s] for s in common)
        added = len(current.keys() - old.keys())
        removed = len(old.keys() - current.keys())
        self.previous = current or None
        n = len(self.recent)
        mean = sum(r for r, _ in self.recent) / n
        goals = sum(g for _, g in self.recent)
        cv = math.sqrt(sum((r-mean)**2 for r, _ in self.recent)/n)/abs(mean) if abs(mean) >= 1e-9 else None
        reward_stable = episodes >= MIN_EPISODES and goals == n and cv is not None and cv < THRESHOLD
        return dict(reward_mean=mean, reward_cv=cv, goals_in_window=goals, window=n,
                    reward_stable=reward_stable, policy_stable=self.matching >= MATCHING_INTERVALS,
                    matching_intervals=self.matching, observed_states=len(current), common=len(common),
                    changed=changed, added=added, removed=removed)
