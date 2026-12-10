"""Masked Q-learning with BRein 3.3.6 reward and greedy-policy stability stopping."""
import argparse, csv, json, math, platform, random, statistics, time
from pathlib import Path
import numpy as np


from convergence import Stability, greedy, CHECK_INTERVAL

MASK64 = (1 << 64) - 1


def train(env, args, starts):
    seed = args.seed & MASK64
    rng = random.Random(seed)
    starts_rng = random.Random(seed ^ 0x49A1B2C3D4E5)
    q = [[args.initial_q]*env.action_space.n for _ in range(env.observation_space.n)]
    seen=set(); decisions=set(); episodes=[]; checkpoints=[]; total=0; goals=0
    stability = Stability()
    reason = 'EPISODE_LIMIT'
    start=time.perf_counter()
    for ep in range(args.episodes):
        if total >= args.interactions: break
        k = 0 if args.initial_mode == 'fixed' else starts_rng.randrange(len(starts)) if args.initial_mode in ('uniform','random') else ep % len(starts)
        s,info=env.reset(seed=(seed ^ 0x5DEECE66D) if ep==0 else None, options={'initial_id':starts[k]})
        seen.add(s); ret=0.; factor=1.; raw=0.; steps=0; e=ep+1
        epsilon = args.epsilon_min+(args.epsilon-args.epsilon_min)*math.exp(-args.epsilon_decay_rate*ep) if args.epsilon_decay else args.epsilon
        done=trunc=False
        while not (done or trunc) and total < args.interactions:
            valid=info['valid_actions']; decisions.add(s)
            a=rng.choice(valid) if rng.random()<epsilon else rng.choice(greedy(q,s,valid))
            t,r,done,trunc,next_info=env.step(a)
            # Time limits truncate the trajectory, not the underlying MDP.
            target=r if done else r+args.gamma*max(q[t][b] for b in next_info['valid_actions'])
            q[s][a]+=args.alpha*(target-q[s][a])
            if not math.isfinite(q[s][a]): raise RuntimeError('Non-finite Q-value')
            ret+=factor*r; raw+=r; factor*=args.gamma; total+=1; steps+=1
            seen.add(t); s,info=t,next_info
        goals+=int(done)
        outcome='GOAL' if done else 'STEP_LIMIT' if trunc else 'TRANSITION_BUDGET'
        episodes.append(dict(episode=e,interactions=total,steps=steps,success=int(done),discounted_return=ret,reward=raw,
                             outcome=outcome,epsilon=epsilon,initial_id=starts[k]))
        stability.record(raw,done)
        if ep % CHECK_INTERVAL == 0:
            check=stability.checkpoint(e,q,decisions,env.model.valid)
            checkpoints.append(dict(episode=e,interactions=total,**check))
            if args.convergence and check['reward_stable'] and (not args.policy_stability or check['policy_stable']):
                reason='REWARD_AND_GREEDY_STABILITY' if args.policy_stability else 'REWARD_STABILITY'
                break
        if total>=args.interactions:
            reason='TRANSITION_BUDGET'
    elapsed=time.perf_counter()-start
    return q,decisions,episodes,checkpoints,dict(episodes=len(episodes),interactions=total,goals=goals,visited_states=len(seen),decision_states=len(decisions),stop=reason,training_seconds=elapsed,us_per_interaction=elapsed/total*1e6)


def evaluate(env,q,decisions,args):
    rng=random.Random(args.seed & MASK64); returns=[]; lengths=[]; unknown=0; initial=set(); start=time.perf_counter()
    for e in range(args.eval_episodes):
        s,info=env.reset(seed=(args.seed & MASK64) if e==0 else None); initial.add(s)
        ret=0.; factor=1.; steps=0; un=False
        done=trunc=False
        while not(done or trunc):
            valid=info['valid_actions']; un|=s not in decisions
            a=rng.choice(valid if s not in decisions else greedy(q,s,valid))
            s,r,done,trunc,info=env.step(a); ret+=factor*r; factor*=args.gamma; steps+=1
        returns.append(ret); unknown+=int(un)
        if done: lengths.append(steps)
    n=len(returns); mean=statistics.mean(returns); sd=statistics.stdev(returns) if n>1 else 0.
    return dict(episodes=n,distinct_initial_states=len(initial),goals=len(lengths),success_rate=len(lengths)/n,
                mean_return=mean,sd_return=sd,ci95=[mean-1.96*sd/math.sqrt(n),mean+1.96*sd/math.sqrt(n)],
                mean_success_length=statistics.mean(lengths) if lengths else None,episodes_with_unknown=unknown,evaluation_seconds=time.perf_counter()-start)


def main():
    config=json.loads(Path(__file__).with_name('training_config.json').read_text())
    c=config['parameters']
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--episodes',type=int,default=int(c['maxEpisodes']))
    p.add_argument('--interactions',type=int,default=int(c['transitionBudget']))
    p.add_argument('--seed',type=int,default=int(config['effective_seed_unsigned']))
    for opt,key in [('alpha','alpha'),('gamma','gamma'),('epsilon','epsilon'),('initial-q','initialQ'),('epsilon-min','epsilonMin'),('epsilon-decay-rate','epsilonDecayRate')]:
        p.add_argument('--'+opt,type=float,default=float(c[key]))
    p.add_argument('--epsilon-decay',action=argparse.BooleanOptionalAction,default=c['epsilonDecay']=='true')
    p.add_argument('--convergence',action=argparse.BooleanOptionalAction,default=c['convergenceEnabled']=='true')
    p.add_argument('--policy-stability',action=argparse.BooleanOptionalAction,default=c['policyStabilityRequired']=='true')
    p.add_argument('--horizon','--steps',dest='horizon',type=int,default=int(c['stepsPerEpisode']))
    p.add_argument('--eval-horizon',type=int,default=100)
    p.add_argument('--eval-episodes',type=int,default=25000)
    p.add_argument('--initial-mode',choices=['round_robin','uniform','random','fixed'],default=c['initialMode'].lower())
    p.add_argument('--output',default='results')
    args=p.parse_args()
    if min(args.episodes,args.interactions,args.horizon,args.eval_horizon)<1 or args.eval_episodes<0 or not 0<args.alpha<=1 or not 0<=args.gamma<1 or not 0<=args.epsilon<=1 or not 0<=args.epsilon_min<=1 or not math.isfinite(args.epsilon_decay_rate) or args.epsilon_decay_rate<0 or not math.isfinite(args.initial_q): p.error('Invalid parameter')
    import gymnasium
    from safecab_env import SafeCabEnv
    start=time.perf_counter(); env=SafeCabEnv(args.initial_mode,args.horizon)
    # Only the initial-state order is imported; transition tables are independent.
    starts=tuple(env.model.ids[tuple(s)] for s in config['initial_states_semantic'])
    if len(starts)!=len(set(starts)) or set(starts)!=set(env.model.initial): raise ValueError('Initial pool mismatch')
    init_time=time.perf_counter()-start
    q,decisions,rows,checkpoints,metrics=train(env,args,starts)
    result=dict(parameters=vars(args),versions=dict(python=platform.python_version(),gymnasium=gymnasium.__version__,numpy=np.__version__,platform=platform.platform(),processor=platform.processor()),graph=env.model.counts,initialisation_seconds=init_time,training=metrics)
    if args.eval_episodes:
        eval_env=SafeCabEnv('uniform',args.eval_horizon)
        result['evaluation']=evaluate(eval_env,q,decisions,args)
    path=Path(args.output); path.mkdir(parents=True,exist_ok=True)
    (path/'summary.json').write_text(json.dumps(result,indent=2)+'\n')
    with (path/'training.csv').open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=rows[0].keys()); w.writeheader(); w.writerows(rows)
    with (path/'checkpoints.csv').open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=checkpoints[0].keys()); w.writeheader(); w.writerows(checkpoints)
    np.save(path/'q_values.npy',np.asarray(q))
    (path/'states.json').write_text(json.dumps(env.model.states))
    (path/'decision_states.json').write_text(json.dumps(sorted(decisions)))
    print(json.dumps(result,indent=2))

if __name__=='__main__': main()
