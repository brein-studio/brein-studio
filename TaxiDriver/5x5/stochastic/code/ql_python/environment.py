"""Standalone, standard-library environment generated from a B transition graph."""
import json
import math
import operator
from pathlib import Path

DEFAULT_METADATA = Path(__file__).with_name("metadata.json")
from rng import Random64


class Environment:
    """reset -> (state ID, info); step -> (ID, reward, terminated, truncated, info).

    Action IDs are state-local decisions encoded as global integer table IDs.
    Unknown destinations and invalid actions raise errors (not terminal rewards).
    """
    def __init__(self, metadata=DEFAULT_METADATA, *, seed=None, max_steps=300, allow_partial=False):
        self.data = json.loads(Path(metadata).read_text(encoding="utf-8"))
        if self.data.get("schema") != "brein-c-graph/v1" or "outcomes" not in self.data:
            raise ValueError("An environment export is required")
        self.complete = bool(self.data["proB_exploration_certified_complete"] and self.data["transition_graph_closed"])
        if not self.complete and not allow_partial:
            raise ValueError("Graph is not certified complete; use allow_partial=True explicitly")
        self.states = self.data["states"]
        self.actions = self.data["actions"]
        self.outcomes = self.data["outcomes"]
        self.initial_states = tuple(self.data["initial_states"])
        self.by_state = [[] for _ in self.states]
        if not self.initial_states or any(not 0 <= s < len(self.states) for s in self.initial_states):
            raise ValueError("Invalid initial states")
        for i, state in enumerate(self.states):
            if state["id"] != i:
                raise ValueError("Noncontiguous state IDs")
        seen = []
        for i, action in enumerate(self.actions):
            if action["id"] != i or not 0 <= action["source"] < len(self.states) or not action["outcomes"]:
                raise ValueError("Invalid action table")
            self.by_state[action["source"]].append(i)
            if any(not isinstance(j, int) or not 0 <= j < len(self.outcomes) for j in action["outcomes"]):
                raise ValueError("Invalid outcome ID")
            seen.extend(action["outcomes"])
            outcomes = [self.outcomes[j] for j in action["outcomes"]]
            if any(o["action"] != i or not math.isfinite(o["probability"]) or o["probability"] < 0
                   or not math.isfinite(o["reward"]) or not -1 <= o["destination"] < len(self.states) for o in outcomes):
                raise ValueError("Invalid outcome table")
            if not math.isclose(sum(o["probability"] for o in outcomes), 1., rel_tol=0., abs_tol=1e-9):
                raise ValueError("Invalid probability distribution")
            if self.data["transition_graph_closed"] and any(o["destination"] < 0 for o in outcomes):
                raise ValueError("Closed graph contains unknown destination")
        if seen != list(range(len(self.outcomes))) or any(o["id"] != i for i, o in enumerate(self.outcomes)):
            raise ValueError("Noncontiguous or orphan outcomes")
        if max_steps is not None and (not isinstance(max_steps, int) or max_steps <= 0):
            raise ValueError("max_steps must be positive or None")
        self.max_steps = max_steps
        self.rng = Random64(int(self.data["seed_unsigned"]) if seed is None else seed)
        self.state = None
        self.steps = 0
        self.status = "UNKNOWN_STATE"

    def enabled_actions(self, state=None):
        if state is None:
            if self.status not in ("OK", "STEP_LIMIT"):
                return ()
            state = self.state
        if state is None or not 0 <= state < len(self.states):
            return ()
        if self.states[state]["goal"] or self.states[state]["deadlock"]:
            return ()
        return tuple(self.by_state[state])

    def _status(self):
        if self.states[self.state]["goal"]:
            return "GOAL"
        if self.states[self.state]["deadlock"]:
            return "DEADLOCK"
        return "OK"

    def info(self):
        if self.state is None or self.state < 0:
            return {"state": self.state, "variables": {}, "enabled_actions": (), "status": self.status, "steps": self.steps}
        return {"state": self.state, "variables": dict(self.states[self.state]["variables"]),
                "enabled_actions": self.enabled_actions(), "status": self.status,
                "steps": self.steps}

    def reset(self, *, seed=None, initial=0):
        if not isinstance(initial, int) or not 0 <= initial < len(self.initial_states):
            raise ValueError("Unknown initial-state index")
        if seed is not None:
            self.rng.seed(seed)
        self.state = self.initial_states[initial]
        self.steps = 0
        self.status = self._status()
        return self.state, self.info()

    def step(self, action):
        if self.status != "OK":
            raise RuntimeError(f"Reset required: {self.status}")
        try:
            action = operator.index(action)
        except TypeError as ex:
            raise ValueError("Action ID must be an integer") from ex
        if action not in self.enabled_actions():
            raise ValueError(f"Unavailable action {action} in state {self.state}")
        draw = self.rng.uniform()
        outcomes = [self.outcomes[j] for j in self.actions[action]["outcomes"]]
        chosen = None
        for outcome in outcomes:
            draw -= outcome["probability"]
            if draw < 0:
                chosen = outcome
                break
        if chosen is None:
            chosen = next(o for o in reversed(outcomes) if o["probability"] > 0)
        previous = self.state
        self.state = chosen["destination"]
        self.steps += 1
        if self.state < 0:
            self.status = "UNKNOWN_DESTINATION"
            raise RuntimeError("UNKNOWN_DESTINATION: partial graph cannot continue")
        self.status = self._status()
        terminated = self.status in ("GOAL", "DEADLOCK")
        truncated = not terminated and self.max_steps is not None and self.steps >= self.max_steps
        if truncated:
            self.status = "STEP_LIMIT"
        info = self.info()
        info.update(previous=previous, action=action, operation=chosen["operation"],
                    parameters=chosen["parameters"], probability=chosen["probability"])
        return self.state, chosen["reward"], terminated, truncated, info
