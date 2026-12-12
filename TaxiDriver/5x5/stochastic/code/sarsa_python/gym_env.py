"""Optional Gymnasium adapter. Use an action-mask-aware agent.

pip install gymnasium (NumPy is a Gymnasium dependency).
The standalone environment.py does not need either package.
"""
import gymnasium as gym
import numpy as np
from environment import Environment, DEFAULT_METADATA


class BReinEnv(gym.Env):
    metadata = {"render_modes": []}

    def __init__(self, graph=DEFAULT_METADATA, *, max_steps=300, random_initial=False):
        super().__init__()
        self.core = Environment(graph, max_steps=max_steps)
        self.random_initial = random_initial
        self.observation_space = gym.spaces.Discrete(len(self.core.states))
        self.action_space = gym.spaces.Discrete(max(1, len(self.core.actions)))

    def _info(self, info):
        mask = np.zeros(self.action_space.n, dtype=np.int8)
        mask[list(info["enabled_actions"])] = 1
        info["action_mask"] = mask
        return info

    def reset(self, *, seed=None, options=None):
        super().reset(seed=seed)
        options = options or {}
        if "initial" in options:
            initial = options["initial"]
        elif self.random_initial:
            initial = int(self.np_random.integers(len(self.core.initial_states)))
        else:
            initial = 0
        state, info = self.core.reset(seed=seed, initial=initial)
        return state, self._info(info)

    def step(self, action):
        state, reward, terminated, truncated, info = self.core.step(action)
        return state, reward, terminated, truncated, self._info(info)

    def action_masks(self):
        return self._info(self.core.info())["action_mask"].astype(bool)
