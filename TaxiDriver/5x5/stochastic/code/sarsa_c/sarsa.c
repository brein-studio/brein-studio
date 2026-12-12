/* Tabular TD training using the frozen configuration of the selected BRein run. */
#define _POSIX_C_SOURCE 200809L
#include "environment.h"
#include "graph_fingerprint.h"
#include "training_config.h"
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <limits.h>
#include <inttypes.h>
#include <math.h>
#include <string.h>
#include <time.h>

#ifdef TRAIN_SARSA
static const bool sarsa = true;
#define LEARNER_NAME "sarsa"
#else
static const bool sarsa = false;
#define LEARNER_NAME "qlearning"
#endif

static uint64_t number(const char *s, bool signed_seed) {
    char *end; errno=0; unsigned long long v=strtoull(s,&end,10);
    if(errno || !*s || *end || (!signed_seed && (*s=='-' || !v))) {
        fprintf(stderr,"Invalid integer: %s\n",s); exit(2);
    }
    return (uint64_t)v;
}
static double maximum(const BAction *actions, size_t count, const double *q) {
    double m=-INFINITY;
    for(size_t i=0;i<count;i++) if(q[actions[i].id]>m) m=q[actions[i].id];
    return m;
}
static ActionId greedy(const EnvObservation *obs,const double *q,Executor *rng) {
    double m=maximum(obs->actions,obs->action_count,q); size_t n=0;
    for(size_t i=0;i<obs->action_count;i++) if(q[obs->actions[i].id]==m) n++;
    size_t index=executor_uniform_index(rng,n);
    for(size_t i=0;i<obs->action_count;i++) if(q[obs->actions[i].id]==m && index--==0) return obs->actions[i].id;
    return NO_ACTION;
}
static ActionId epsilon_greedy(const EnvObservation *obs, const double *q, Executor *rng, double epsilon) {
    if (!obs->action_count) return NO_ACTION;
    return executor_uniform(rng) < epsilon
        ? obs->actions[executor_uniform_index(rng, obs->action_count)].id : greedy(obs, q, rng);
}
static bool checkpoint(const double *q,const bool *known,bool *previous_known,bool *previous_greedy) {
    bool same=true, any=false;
    for(size_t i=0;i<graph_state_count;i++) {
        const BState *s=&graph_states[i];
        if(known[i]!=previous_known[i]) same=false;
        previous_known[i]=known[i];
        if(!known[i]) continue;
        any=true; double m=maximum(graph_actions+s->action_first,s->action_count,q);
        for(size_t j=0;j<s->action_count;j++) {
            ActionId a=graph_actions[s->action_first+j].id; bool winner=q[a]==m;
            if(winner!=previous_greedy[a]) same=false;
            previous_greedy[a]=winner;
        }
    }
    return any && same;
}
static bool stable_rewards(const double *r,const bool *g,unsigned long episodes) {
    if(episodes<100) return false;
    double mean=0,var=0;
    for(size_t i=0;i<20;i++){if(!g[i])return false; mean+=r[i];}
    mean/=20.; if(fabs(mean)<1e-9)return false;
    for(size_t i=0;i<20;i++)var+=(r[i]-mean)*(r[i]-mean);
    return sqrt(var/20.)/fabs(mean)<.01;
}
static void save(const char *path,const double *q) {
    FILE *f=fopen(path,"wx"); if(!f){perror(path);exit(2);}
    fprintf(f,"# graph_sha256=%s\nstate,action,q_value,greedy\n",BREIN_GRAPH_SHA256);
    for(size_t i=0;i<graph_state_count;i++){
        const BState *s=&graph_states[i]; if(s->goal||s->deadlock||!s->action_count)continue;
        double m=maximum(graph_actions+s->action_first,s->action_count,q);
        for(size_t j=0;j<s->action_count;j++){
            ActionId a=graph_actions[s->action_first+j].id;
            fprintf(f,"%d,%d,%.17g,%d\n",s->id,a,q[a],q[a]==m);
        }
    }
    if(fclose(f)){perror(path);exit(2);}
}
int main(int argc,char **argv) {
    uint64_t budget=TRAIN_BUDGET, seed=TRAIN_SEED;
    unsigned long episodes=TRAIN_EPISODES,horizon=TRAIN_STEPS;
    bool convergence=TRAIN_CONVERGENCE; const char *output=NULL;
    for(int i=1;i<argc;i++){
        const char *a=argv[i];
        if(!strcmp(a,"--help")){puts("Usage: ./" LEARNER_NAME " [--episodes N] [--seed N] [--steps N] [--interactions N] [--no-convergence] [--q-output FILE]");return 0;}
        if(!strcmp(a,"--no-convergence")){convergence=false;continue;}
        if(i+1>=argc){fprintf(stderr,"Missing value: %s\n",a);return 2;}
        const char *v=argv[++i];
        if(!strcmp(a,"--episodes")){uint64_t n=number(v,false);if(n>INT_MAX)return 2;episodes=(unsigned long)n;}
        else if(!strcmp(a,"--steps")){uint64_t n=number(v,false);if(n>INT_MAX)return 2;horizon=(unsigned long)n;}
        else if(!strcmp(a,"--seed"))seed=number(v,true);
        else if(!strcmp(a,"--interactions"))budget=number(v,false);
        else if(!strcmp(a,"--q-output"))output=v;
        else {fprintf(stderr,"Unknown option: %s\n",a);return 2;}
    }
    if(!graph_closed||!graph_prob_exhaustive){fprintf(stderr,"Training requires a certified complete graph.\n");return 2;}
    double *q=malloc((graph_action_count?graph_action_count:1)*sizeof *q);
    bool *known=calloc(graph_state_count,sizeof *known),*old=calloc(graph_state_count,sizeof *old),*winners=calloc(graph_action_count?graph_action_count:1,sizeof *winners);
    if(!q||!known||!old||!winners)return 2;
    for(size_t i=0;i<graph_action_count;i++)q[i]=TRAIN_INITIAL_Q;
    Environment env; Executor agent_rng,start_rng;
    environment_init(&env,seed^UINT64_C(0x5DEECE66D),horizon);
    executor_seed(&agent_rng,seed);executor_seed(&start_rng,seed^UINT64_C(0x49A1B2C3D4E5));
    uint64_t interactions=0; unsigned long done=0,goals=0,deadlocks=0,limits=0,budget_stops=0;
    double recent[20]={0};bool successes[20]={false};unsigned matching=0;
    const char *reason="EPISODE_LIMIT";
    struct timespec start, end;
    if(clock_gettime(CLOCK_MONOTONIC,&start))return 2;
    for(unsigned long ep=0;ep<episodes && interactions<budget;ep++){
        size_t k=TRAIN_INITIAL_MODE==0?0:TRAIN_INITIAL_MODE==1?executor_uniform_index(&start_rng,TRAIN_INITIAL_COUNT):ep%TRAIN_INITIAL_COUNT;
        EnvObservation obs=environment_reset(&env,training_initial_indices[k]);
        double epsilon=TRAIN_DECAY?TRAIN_EPSILON_MIN+(TRAIN_EPSILON-TRAIN_EPSILON_MIN)*exp(-TRAIN_DECAY_RATE*(double)ep):TRAIN_EPSILON;
        bool terminal_start = obs.status == EXEC_GOAL || obs.status == EXEC_DEADLOCK;
        ActionId next_action = sarsa && obs.status == EXEC_OK
            ? epsilon_greedy(&obs, q, &agent_rng, epsilon) : NO_ACTION;
        double total=0;
        while(obs.status==EXEC_OK && interactions<budget){
            if(!obs.action_count)return 2;
            known[obs.state]=true;
            ActionId a = sarsa ? next_action : epsilon_greedy(&obs, q, &agent_rng, epsilon);
            if (a == NO_ACTION) return 2;
            EnvStep step=environment_step(&env,a);
            if(step.transition.status!=EXEC_OK&&step.transition.status!=EXEC_GOAL&&step.transition.status!=EXEC_DEADLOCK){fprintf(stderr,"Transition error: %s\n",executor_status_name(step.transition.status));return 2;}
            double future = 0;
            if (!step.terminated) {
                if (sarsa) {
                    /* Nonterminal truncation still selects a' using the pre-update table. */
                    next_action = epsilon_greedy(&step.observation, q, &agent_rng, epsilon);
                    if (next_action == NO_ACTION) return 2;
                    future = q[next_action];
                } else {
                    future = maximum(step.observation.actions, step.observation.action_count, q);
                }
            }
            q[a]+=TRAIN_ALPHA*(step.transition.reward+TRAIN_GAMMA*future-q[a]);
            if(!isfinite(q[a]))return 2;
            total+=step.transition.reward;interactions++;obs=step.observation;
        }
        done++;successes[ep%20]=obs.status==EXEC_GOAL;recent[ep%20]=total;
        if(obs.status==EXEC_GOAL)goals++;else if(obs.status==EXEC_DEADLOCK)deadlocks++;else if(obs.status==EXEC_STEP_LIMIT)limits++;else if(obs.status==EXEC_OK)budget_stops++;else return 2;
        if(ep%100==0 && !(sarsa && terminal_start)){matching=checkpoint(q,known,old,winners)?matching+1:0;
            if(convergence&&stable_rewards(recent,successes,done)&&(!TRAIN_POLICY_STABILITY||matching>=2)){
                reason=TRAIN_POLICY_STABILITY?"REWARD_AND_GREEDY_STABILITY":"REWARD_STABILITY";break;
            }
        }
        if(interactions>=budget)reason="TRANSITION_BUDGET";
    }
    if(clock_gettime(CLOCK_MONOTONIC,&end))return 2;
    double elapsed=(double)(end.tv_sec-start.tv_sec)+(double)(end.tv_nsec-start.tv_nsec)/1e9;
    printf("training episodes=%lu interactions=%" PRIu64 " goals=%lu deadlocks=%lu truncated=%lu budget_stops=%lu stop=%s seconds=%.9f\n",done,interactions,goals,deadlocks,limits,budget_stops,reason,elapsed);
    if(output)save(output,q);
    free(q);free(known);free(old);free(winners);return 0;
}
