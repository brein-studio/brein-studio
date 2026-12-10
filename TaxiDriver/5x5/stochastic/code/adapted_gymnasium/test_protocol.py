"""Tests for the stopping rule and the masked Gymnasium environment."""
import json
from pathlib import Path
import unittest
import numpy as np
from convergence import Stability
from safecab_env import SafeCabEnv


class ProtocolTests(unittest.TestCase):
    def test_three_identical_nonempty_checkpoints(self):
        rule = Stability()
        for _ in range(20): rule.record(990., True)
        q = [[1.,1.],[0.,0.]]; valid = [(0,1),(0,1)]
        self.assertFalse(rule.checkpoint(101,q,{0},valid)['policy_stable'])
        self.assertFalse(rule.checkpoint(201,q,{0},valid)['policy_stable'])
        self.assertTrue(rule.checkpoint(301,q,{0},valid)['policy_stable'])
        # A change in the argmax set, even resolving a tie, resets stability.
        q[0][0]=2.
        self.assertFalse(rule.checkpoint(401,q,{0},valid)['policy_stable'])
        self.assertFalse(rule.checkpoint(501,q,{0},valid)['policy_stable'])
        self.assertFalse(rule.checkpoint(601,q,{0,1},valid)['policy_stable'])
        self.assertFalse(rule.checkpoint(701,q,{0,1},valid)['policy_stable'])
        self.assertTrue(rule.checkpoint(801,q,{0,1},valid)['policy_stable'])

    def test_reward_gate(self):
        q=[[0.]]; valid=[(0,)]; known={0}
        rule=Stability()
        for _ in range(20): rule.record(990.,True)
        self.assertFalse(rule.checkpoint(1,q,known,valid)['reward_stable'])
        self.assertTrue(rule.checkpoint(101,q,known,valid)['reward_stable'])
        rule.record(990.,False)
        self.assertFalse(rule.checkpoint(201,q,known,valid)['reward_stable'])
        for i in range(20): rule.record(1000. if i%2 else 900.,True)
        self.assertFalse(rule.checkpoint(301,q,known,valid)['reward_stable'])
        for _ in range(20): rule.record(0.,True)
        self.assertFalse(rule.checkpoint(401,q,known,valid)['reward_stable'])

    def test_initial_pool_and_seeded_masked_step(self):
        env=SafeCabEnv()
        config=json.loads(Path(__file__).with_name('training_config.json').read_text())
        starts=[env.model.ids[tuple(s)] for s in config['initial_states_semantic']]
        self.assertEqual(len(starts),252)
        self.assertEqual(set(starts),set(env.model.initial))
        for start in starts:
            def run():
                s,info=env.reset(seed=42,options={'initial_id':start})
                self.assertEqual(s,start)
                self.assertTrue(env.observation_space.contains(s))
                self.assertEqual(set(np.flatnonzero(info['action_mask'])),set(info['valid_actions']))
                return env.step(info['valid_actions'][0])
            a,b=run(),run()
            self.assertEqual(a[:4],b[:4]); np.testing.assert_array_equal(a[4]['action_mask'],b[4]['action_mask'])

if __name__=='__main__': unittest.main()
