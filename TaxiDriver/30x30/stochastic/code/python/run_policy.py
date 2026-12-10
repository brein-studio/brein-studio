"""Execute the exported policy on the generated Python environment."""
import argparse
from environment import Environment
from csv_policy import CsvPolicy

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--initial", type=int, default=0)
    parser.add_argument("--seed", type=int)
    parser.add_argument("--steps", type=int, default=300)
    parser.add_argument("--allow-partial", action="store_true")
    parser.add_argument("--policy", help="External Q-table CSV")
    args = parser.parse_args()
    env = Environment(seed=args.seed, max_steps=args.steps, allow_partial=args.allow_partial)
    if args.policy:
        policy = CsvPolicy(args.policy, env)
    else:
        if not env.data["policy_included"]:
            parser.error("Use --policy FILE with an environment-only export")
        from policy import Policy
        policy = Policy(seed=args.seed)
        policy.check_compatible(env)
    state, info = env.reset(initial=args.initial)
    print("initial", state, info["variables"])
    total = 0.
    while info["status"] == "OK":
        action = policy.select(state, rng=env.rng)
        if action is None:
            raise SystemExit(f"NO_POLICY: {state}")
        state, reward, terminated, truncated, info = env.step(action)
        total += reward
        print(f"step={info['steps']} action={action} {info['operation']}({info['parameters']}) p={info['probability']} reward={reward} next={state} status={info['status']}")
    print("final", info["status"], "return", total)
