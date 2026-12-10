"""Independent table-based implementation of TaxiDriver_5x5_Stochastic_MultiInit.
No BRein graph is read by this model. Coordinates use B's north-positive y.
"""
from collections import deque

SIZE = 5
LOCS = {1: (0, 4), 2: (4, 4), 3: (0, 0), 4: (3, 0)}
DANGER = {(2, 4), (1, 2), (2, 2), (2, 0)}
ACTIONS = ('south', 'north', 'east', 'west', 'pickup', 'dropoff')
MOVES = ((0, -1), (0, 1), (1, 0), (-1, 0))
# State: taxiX, taxiY, passengerLoc, destination, passengerInTaxi, delivered

def initial_states():
    return [(x,y,p,d,0,0) for d in LOCS for p in LOCS if p != d
            for x in range(SIZE) for y in range(SIZE) if (x,y) not in DANGER]

def transitions(s):
    """action -> tuple of (probability, successor, reward, terminated)."""
    x,y,p,d,on,done = s
    if done: return {}
    result = {}
    for a,(dx,dy) in enumerate(MOVES):
        nx,ny = x+dx,y+dy
        if 0 <= nx < SIZE and 0 <= ny < SIZE:
            succ = (nx,ny,p,d,on,0)
            result[a] = ((0.2,succ,-1,False),(0.8,s,-10,False)) if (x,y) in DANGER else ((1.,succ,-1,False),)
    if not on and (x,y)==LOCS[p]:
        result[4] = ((1.,(x,y,p,d,1,0),-1,False),)
    if on and (x,y)==LOCS[d]:
        result[5] = ((1.,(x,y,p,d,0,1),1000,True),)
    return result

class Model:
    def __init__(self):
        self.states = initial_states()
        self.ids = {s:i for i,s in enumerate(self.states)}
        self.initial = tuple(range(len(self.states)))
        self.P = []
        todo = deque(self.states)
        while todo:
            s=todo.popleft()
            row={}
            for a,outcomes in transitions(s).items():
                out=[]
                for prob,t,r,done in outcomes:
                    if t not in self.ids:
                        self.ids[t]=len(self.states); self.states.append(t); todo.append(t)
                    out.append((prob,self.ids[t],r,done))
                row[a]=tuple(out)
            self.P.append(row)
        self.valid = [tuple(row) for row in self.P]
        self.counts = dict(initial_states=len(self.initial),states=len(self.states),
                           decision_states=sum(bool(row) for row in self.P),
                           actions=sum(len(row) for row in self.P),
                           outcomes=sum(len(out) for row in self.P for out in row.values()))

    def sample(self,s,a,rng):
        out=self.P[s][a]
        if len(out)==1: return out[0]
        u=rng.random()
        return out[0] if u < out[0][0] else out[1]
