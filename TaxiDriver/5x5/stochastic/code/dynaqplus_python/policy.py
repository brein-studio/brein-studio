"""Independent exported decision table. No environment module required."""
import json
from rng import Random64
from pathlib import Path


class Policy:
    def __init__(self, metadata=Path(__file__).with_name("metadata.json"), *, seed=None):
        self.data = json.loads(Path(metadata).read_text(encoding="utf-8"))
        if self.data.get("policy_algorithm") == "NONE":
            raise ValueError("No exported policy")
        self.states = self.data["states"]
        self.decisions = {p["state"]: tuple(p["candidates"]) for p in self.data["policy"]}
        actions = self.data["actions"]
        for state, choices in self.decisions.items():
            if not 0 <= state < len(self.states) or not choices or any(
                    not 0 <= a < len(actions) or actions[a]["source"] != state for a in choices):
                raise ValueError("Invalid policy decision table")
        self.rng = Random64(int(self.data["seed_unsigned"]) if seed is None else seed)

    def check_compatible(self, environment):
        fingerprint = self.data.get("id_mapping_sha256")
        if not fingerprint or fingerprint != environment.data.get("id_mapping_sha256"):
            raise ValueError("Incompatible local state/action mapping")
        for key in ("machine_sha256", "simb_profile_sha256"):
            if self.data.get(key) != environment.data.get(key):
                raise ValueError(f"Incompatible model/profile: {key}")

    def candidates(self, state):
        if not isinstance(state, int) or not 0 <= state < len(self.states):
            raise ValueError("UNKNOWN_STATE")
        if self.states[state]["goal"] or self.states[state]["deadlock"]:
            return ()
        return self.decisions.get(state, ())

    def select(self, state, *, rng=None):
        actions = self.candidates(state)
        if not actions:
            return None
        if len(actions) == 1:
            return actions[0]
        return actions[(self.rng if rng is None else rng).index(len(actions))]
