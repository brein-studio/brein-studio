"""Compare independently generated transitions against the BRein export; not used in training."""
import json
from pathlib import Path
from safecab_model import Model,ACTIONS

m=Model(); g=json.loads(Path(__file__).with_name('reference_graph.json').read_text())
keys=('taxiX','taxiY','passengerLoc','destination','passengerInTaxi','delivered')
ref={s['id']:tuple(int(s['variables'][k]) for k in keys) for s in g['states']}
assert g['graphClosed'] and g['probExhaustive']
assert set(ref.values())==set(m.states), 'State mismatch'
assert {ref[i] for i in g['initialStates']}=={m.states[i] for i in m.initial}, 'Initial mismatch'
assert all(s['goal']==bool(ref[s['id']][-1]) for s in g['states'])
assert all(not s['deadlock'] for s in g['states'] if not s['goal'])
ref_actions={a['id']:(ref[a['state']],a['label']) for a in g['actions']}
actual_actions={(m.states[s],ACTIONS[a]) for s,row in enumerate(m.P) for a in row}
assert actual_actions==set(ref_actions.values()), 'Enabled action mismatch'
expected={(ref_actions[o['action']][0],ref_actions[o['action']][1],ref[o['destination']],round(o['probability'],12),o['reward']) for o in g['outcomes']}
actual={(m.states[s],ACTIONS[a],m.states[t],round(p,12),r) for s,row in enumerate(m.P) for a,out in row.items() for p,t,r,done in out}
assert expected==actual, f'Outcome mismatch: {len(expected-actual)} missing, {len(actual-expected)} extra'
assert m.counts==dict(initial_states=252,states=612,decision_states=600,actions=1944,outcomes=2280)
print('PASS: identical states, initial states, enabled actions, successor states, rewards and probabilities.')
print(m.counts)
