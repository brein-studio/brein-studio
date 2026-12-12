"""Independent Q-learning using the selected BRein run's frozen configuration."""
import argparse
import csv
import json
import math
import random
import time
from pathlib import Path
from environment import Environment


def greedy(actions, q, rng):
    best = max(q[a] for a in actions)
    return rng.choice([a for a in actions if q[a] == best])


def epsilon_greedy(actions, q, rng, epsilon):
    return rng.choice(actions) if rng.random() < epsilon else greedy(actions, q, rng)


def main():
    config = json.loads(Path(__file__).with_name('training_config.json').read_text())
    p = config['parameters']
    algorithm = config['algorithm']
    if algorithm not in ('Q_LEARNING', 'SARSA'):
        raise ValueError(f'Unsupported training algorithm: {algorithm}')
    sarsa = algorithm == 'SARSA'
    parser = argparse.ArgumentParser(description=__doc__.replace('Q-learning', 'SARSA') if sarsa else __doc__)
    parser.add_argument('--episodes', type=int, default=int(p['maxEpisodes']))
    parser.add_argument('--steps', type=int, default=int(p['stepsPerEpisode']))
    parser.add_argument('--seed', type=int, default=int(config['effective_seed_unsigned']))
    parser.add_argument('--interactions', type=int, default=int(p['transitionBudget']))
    parser.add_argument('--no-convergence', action='store_true')
    parser.add_argument('--q-output')
    args = parser.parse_args()
    if min(args.episodes, args.steps, args.interactions) <= 0:
        parser.error('budgets must be positive')
    seed = args.seed & ((1 << 64)-1)
    env = Environment(seed=seed ^ 0x5DEECE66D, max_steps=args.steps)
    rng = random.Random(seed)
    starts_rng = random.Random(seed ^ 0x49A1B2C3D4E5)
    starts = config['initial_indices']
    alpha, gamma, epsilon0, epsilon_min, rate, q0 = (float(p[k]) for k in ('alpha','gamma','epsilon','epsilonMin','epsilonDecayRate','initialQ'))
    q = [q0]*len(env.actions)
    known = set()
    recent = []
    previous = None
    matching = 0
    counts = dict(GOAL=0, DEADLOCK=0, STEP_LIMIT=0, TRANSITION_BUDGET=0)
    interactions = done = 0
    reason = 'EPISODE_LIMIT'
    start = time.perf_counter()
    for ep in range(args.episodes):
        if interactions >= args.interactions:
            break
        index = 0 if p['initialMode']=='FIXED' else starts_rng.randrange(len(starts)) if p['initialMode']=='RANDOM' else ep%len(starts)
        state, info = env.reset(initial=starts[index])
        epsilon = epsilon_min+(epsilon0-epsilon_min)*math.exp(-rate*ep) if p['epsilonDecay']=='true' else epsilon0
        terminal_start = info['status'] in ('GOAL', 'DEADLOCK')
        next_action = epsilon_greedy(info['enabled_actions'], q, rng, epsilon) if sarsa and info['status']=='OK' else None
        total = 0.
        while info['status']=='OK' and interactions<args.interactions:
            known.add(state)
            actions = info['enabled_actions']
            action = next_action if sarsa else epsilon_greedy(actions, q, rng, epsilon)
            state,reward,terminated,truncated,info = env.step(action)
            future = 0.
            if not terminated:
                if sarsa:
                    # Nonterminal truncation still selects a' using the pre-update table.
                    next_action = epsilon_greedy(info['enabled_actions'], q, rng, epsilon)
                    future = q[next_action]
                else:
                    future = max(q[a] for a in env.enabled_actions(state))
            q[action] += alpha*(reward+gamma*future-q[action])
            if not math.isfinite(q[action]):
                raise RuntimeError('Non-finite Q-value')
            interactions += 1
            total += reward
        status = 'TRANSITION_BUDGET' if info['status']=='OK' else info['status']
        counts[status] += 1
        done += 1
        recent.append((total,status=='GOAL'))
        recent = recent[-20:]
        if ep%100==0 and not (sarsa and terminal_start):
            current = {}
            for s in known:
                actions = env.enabled_actions(s)
                best = max(q[a] for a in actions)
                current[s] = tuple(a for a in actions if q[a]==best)
            matching = matching+1 if current and current==previous else 0
            previous = current
            mean = sum(r for r,_ in recent)/len(recent)
            stable = done>=100 and all(g for _,g in recent) and abs(mean)>=1e-9 and math.sqrt(sum((r-mean)**2 for r,_ in recent)/len(recent))/abs(mean)<.01
            if not args.no_convergence and p['convergenceEnabled']=='true' and stable and (p['policyStabilityRequired']!='true' or matching>=2):
                reason = 'REWARD_AND_GREEDY_STABILITY' if p['policyStabilityRequired']=='true' else 'REWARD_STABILITY'
                break
        if interactions>=args.interactions:
            reason = 'TRANSITION_BUDGET'
    elapsed = time.perf_counter()-start
    print(json.dumps(dict(episodes=done, interactions=interactions, outcomes=counts, stop=reason, training_seconds=elapsed)))
    if args.q_output:
        with open(args.q_output,'x',newline='',encoding='utf-8') as stream:
            stream.write('# graph_sha256='+env.data['graph_sha256']+'\n')
            writer=csv.writer(stream)
            writer.writerow(('state','action','q_value','greedy'))
            for state in range(len(env.states)):
                actions=env.enabled_actions(state)
                if actions:
                    best=max(q[a] for a in actions)
                    for a in actions:
                        writer.writerow((state,a,q[a],int(q[a]==best)))


if __name__=='__main__':
    main()
