"""Load a complete, state-local Q-table for greedy replay."""
import csv
import math
import warnings


class CsvPolicy:
    def __init__(self, path, env):
        expected = {a: s for s in range(len(env.states)) for a in env.enabled_actions(s)}
        q, flags = {}, {}
        with open(path, newline="", encoding="utf-8") as stream:
            first = stream.readline().rstrip("\r\n")
            if first.startswith("# graph_sha256="):
                if first[15:] != env.data["graph_sha256"]:
                    raise ValueError("Policy graph fingerprint mismatch")
            else:
                warnings.warn("Legacy CSV without graph fingerprint; use only with its original export")
                stream.seek(0)
            reader = csv.reader(stream)
            if next(reader, None) != ["state", "action", "q_value", "greedy"]:
                raise ValueError("Invalid policy CSV header")
            for row in reader:
                if len(row) != 4 or any(not x.isascii() or not x.isdecimal() for x in (row[0], row[1], row[3])):
                    raise ValueError("Invalid policy CSV row")
                s, a, g = int(row[0]), int(row[1]), int(row[3])
                v = float(row[2])
                if a not in expected or expected[a] != s or a in q or g not in (0, 1) or not math.isfinite(v):
                    raise ValueError("Invalid policy decision")
                q[a], flags[a] = v, g
        if q.keys() != expected.keys():
            raise ValueError("Incomplete policy CSV")
        self.decisions = {}
        for s in range(len(env.states)):
            actions = env.enabled_actions(s)
            if actions:
                best = max(q[a] for a in actions)
                if any(flags[a] != (q[a] == best) for a in actions):
                    raise ValueError("Inconsistent greedy flags")
                self.decisions[s] = tuple(a for a in actions if flags[a])

    def select(self, state, *, rng):
        choices = self.decisions.get(state, ())
        return choices[0 if len(choices) == 1 else rng.index(len(choices))] if choices else None
