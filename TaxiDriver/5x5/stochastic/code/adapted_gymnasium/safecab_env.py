"""Gymnasium environment with Taxi-style transition tables and action masks."""
import gymnasium as gym
import numpy as np
from gymnasium import spaces
from safecab_model import Model, ACTIONS

class SafeCabEnv(gym.Env):
    metadata = {'render_modes': []}
    def __init__(self, initial_mode='round_robin', horizon=80):
        super().__init__()
        if initial_mode not in ('round_robin','uniform','random','fixed'): raise ValueError(initial_mode)
        if horizon < 1: raise ValueError('horizon must be positive')
        self.model = Model()
        self.P = self.model.P
        self.initial_set = set(self.model.initial)
        self.observation_space=spaces.Discrete(len(self.model.states))
        self.action_space=spaces.Discrete(len(ACTIONS))
        self.initial_mode=initial_mode; self.horizon=horizon
        self.cursor=0; self.s=None; self.elapsed=0; self.finished=True
        self.masks=np.zeros((len(self.model.states),len(ACTIONS)),dtype=np.int8)
        for s,valid in enumerate(self.model.valid): self.masks[s,list(valid)]=1

    def _info(self):
        return {'action_mask': self.masks[self.s].copy(), 'valid_actions': self.model.valid[self.s]}

    def reset(self, *, seed=None, options=None):
        super().reset(seed=seed)
        if seed is not None: self.cursor=0
        options=options or {}
        if 'initial_id' in options:
            self.s=int(options['initial_id'])
            if self.s not in self.initial_set: raise ValueError('Not an initial state')
        elif self.initial_mode=='fixed':
            self.s=self.model.initial[0]
        elif self.initial_mode=='round_robin':
            self.s=self.model.initial[self.cursor % len(self.model.initial)]; self.cursor+=1
        else:
            self.s=int(self.np_random.choice(self.model.initial))
        self.elapsed=0; self.finished=False
        return self.s,self._info()

    def step(self,action):
        if self.finished: raise RuntimeError('Reset the environment before stepping')
        if action not in self.P[self.s]: raise ValueError(f'Action {action} is not enabled in state {self.s}')
        prob,self.s,reward,terminated=self.model.sample(self.s,action,self.np_random)
        self.elapsed+=1
        truncated=self.elapsed>=self.horizon and not terminated
        self.finished=terminated or truncated
        info=self._info(); info['prob']=prob
        return self.s,reward,terminated,truncated,info
