#include "executor.h"
#ifndef BREIN_ENV_ONLY
#include "policy.h"
#endif
#include "csv_policy.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <errno.h>
#include <limits.h>

static int external_policy;
static size_t candidates(StateId state,const ActionId **actions) {
    if(external_policy) return csv_policy_candidates(state,actions);
#ifndef BREIN_ENV_ONLY
    return policy_candidates(state,actions);
#else
    (void)state; if(actions)*actions=NULL; return 0;
#endif
}
static StepResult replay_step(Executor *e, int detail);
static void usage(const char *program) {
    printf("Usage: %s [--auto|--step] [--seed N] [--initial INDEX] [--steps N]\n"
           "       [--verbose|--diff] [--trace FILE] [--policy FILE]\n"
           "       %s --show-state ID | --show-actions ID | --show-policy ID\n"
           "       %s --list-initials | --stats | --help\n", program, program, program);
}
static int number(const char *s, uint64_t *out) {
    if (!s || !*s) return 0;
    for (const char *p=s; *p; ++p) if (*p<'0' || *p>'9') return 0;
    errno=0; char *end;
    uintmax_t n=strtoumax(s,&end,10);
    if (errno || *end || n>UINT64_MAX) return 0;
    *out=(uint64_t)n; return 1;
}
static const char *value(const BState *s, const char *name) {
    if (s) for (size_t i=0;i<s->variable_count;i++) {
        const BVariable *v=&graph_variables[s->variable_first+i];
        if (!strcmp(v->name,name)) return v->value;
    }
    return NULL;
}
static void print_state(StateId id) {
    const BState *s=graph_find_state(id);
    if (!s) { printf("UNKNOWN_STATE id=%d\n",id); return; }
    printf("State %d [initial=%d goal=%d deadlock=%d]\n",id,s->initial,s->goal,s->deadlock);
    for (size_t i=0;i<s->variable_count;i++) {
        const BVariable *v=&graph_variables[s->variable_first+i];
        printf("  %s = %s\n",v->name,v->value);
    }
}
static void print_diff(StateId before, StateId after) {
    const BState *a=graph_find_state(before), *b=graph_find_state(after);
    if (!a || !b) { print_state(after); return; }
    size_t changes=0;
    printf("State %d -> %d [goal=%d deadlock=%d]\n",before,after,b->goal,b->deadlock);
    for (size_t i=0;i<b->variable_count;i++) {
        const BVariable *v=&graph_variables[b->variable_first+i];
        const char *old=value(a,v->name);
        if (!old || strcmp(old,v->value)) {
            printf("  %s: %s -> %s\n",v->name,old?old:"<absent>",v->value); changes++;
        }
    }
    for (size_t i=0;i<a->variable_count;i++) {
        const BVariable *v=&graph_variables[a->variable_first+i];
        if (!value(b,v->name)) { printf("  %s: %s -> <absent>\n",v->name,v->value); changes++; }
    }
    if (!changes) puts("  (no variable changes)");
}
static void print_action(const BAction *a) {
    printf("  action=%d logical=%s key=%s\n",a->id,a->label,a->key);
    for (size_t i=0;i<a->outcome_count;i++) {
        const BOutcome *o=&graph_outcomes[a->outcome_first+i];
        printf("    outcome=%s(%s) p=%.12g reward=%.12g next=%d\n",
               o->operation,o->parameters,o->probability,o->reward,o->destination);
    }
}
static void observe(StateId state, ActionId action) {
    const BAction *a=graph_find_action(state,action);
    puts("Agent decision; environment distribution (before sampling):");
    if (a) print_action(a); else printf("  invalid action=%d\n",action);
}
static StepResult replay_step(Executor *e,int detail) {
#ifndef BREIN_ENV_ONLY
    if(!external_policy) return executor_policy_step_observed(e,detail==1?observe:NULL);
#endif
    const BState *s=graph_find_state(e->state);
    if(!s||s->goal||s->deadlock) return executor_step(e,NO_ACTION);
    const ActionId *a=NULL; size_t n=candidates(e->state,&a);
    if(!n) { StepResult r={EXEC_NO_POLICY,NO_ACTION,e->state,e->state,0,0,NULL,NULL}; return r; }
    ActionId action=a[n==1?0:executor_uniform_index(e,n)];
    if(detail==1) observe(e->state,action);
    return executor_step(e,action);
}
static int inspect(const char *mode, StateId id) {
    const BState *s=graph_find_state(id);
    if (!s) { print_state(id); return 2; }
    print_state(id);
    if (!strcmp(mode,"--show-actions")) {
        printf("Available logical actions: %zu\n",s->action_count);
        for (size_t i=0;i<s->action_count;i++) print_action(&graph_actions[s->action_first+i]);
    } else if (!strcmp(mode,"--show-policy")) {
        const ActionId *choices=NULL; size_t n=candidates(id,&choices);
        if (s->goal || s->deadlock || !n) { puts("NO_ACTION"); return 0; }
        printf("Policy candidates: %zu (uniform tie breaking)\n",n);
        for (size_t i=0;i<n;i++) {
            const BAction *a=graph_find_action(id,choices[i]);
            if (!a) { puts("BAD_ACTION"); return 2; }
            printf("  selection_probability=%.12g\n",1.0/(double)n); print_action(a);
        }
    }
    return 0;
}
static void stats(void) {
    size_t goals=0, deadlocks=0, controlled=0, eligible=0, stochastic=0;
    for (size_t i=0;i<graph_state_count;i++) {
        const BState *s=&graph_states[i]; goals+=s->goal; deadlocks+=s->deadlock;
        if (!s->goal && !s->deadlock) { eligible++; controlled+=candidates(s->id,NULL)>0; }
    }
    for (size_t i=0;i<graph_action_count;i++) {
        size_t positive=0; const BAction *a=&graph_actions[i];
        for (size_t j=0;j<a->outcome_count;j++) positive+=graph_outcomes[a->outcome_first+j].probability>0;
        stochastic+=positive>1;
    }
    printf("states=%zu actions=%zu outcomes=%zu initials=%zu goals=%zu deadlocks=%zu\n"
           "controlled_states=%zu eligible_states=%zu uncovered_states=%zu stochastic_actions=%zu\n"
           "graph_closed=%d prob_exhaustive=%d\n",graph_state_count,graph_action_count,
           graph_outcome_count,graph_initial_count,goals,deadlocks,controlled,eligible,
           eligible-controlled,stochastic,graph_closed,graph_prob_exhaustive);
}
/* RFC 4180 escaping, including embedded quotes and line breaks. */
static void csv_text(FILE *f,const char *s) {
    fputc('"',f);
    if (s) for (;*s;s++) { if (*s=='"') fputc('"',f); fputc(*s,f); }
    fputc('"',f);
}
static void csv_state(FILE *f,StateId id) {
    const BState *s=graph_find_state(id); fputc('"',f);
    if (s) for (size_t i=0;i<s->variable_count;i++) {
        const BVariable *v=&graph_variables[s->variable_first+i];
        if (i) fputs("; ",f);
        const char *parts[]={v->name," = ",v->value};
        for (size_t j=0;j<3;j++) for (const char *p=parts[j];*p;p++) {
            if (*p=='"') fputc('"',f);
            fputc(*p,f);
        }
    }
    fputc('"',f);
}
static void trace_row(FILE *f,unsigned long step,const StepResult *r,double total,uint64_t seed,size_t initial) {
    const BAction *a=graph_find_action(r->previous,r->action);
    fprintf(f,"%lu,%" PRIu64 ",%zu,%d,%d,",step,seed,initial,r->previous,r->action);
    csv_text(f,a?a->label:NULL); fputc(',',f); csv_text(f,r->operation); fputc(',',f); csv_text(f,r->parameters);
    fprintf(f,",%.17g,%.17g,%.17g,%d,",r->probability,r->reward,total,r->next);
    csv_text(f,executor_status_name(r->status)); fputc(',',f); csv_state(f,r->previous); fputc(',',f); csv_state(f,r->next); fputc('\n',f);
}
int main(int argc, char **argv) {
    uint64_t seed=UINT64_C(42), n; size_t initial=0;
    unsigned long limit=500; int step_mode=0, detail=0;
    const char *trace=NULL, *mode=NULL, *policy_file=NULL; StateId id=0;
    for (int i=1;i<argc;i++) {
        const char *arg=argv[i];
        if (!strcmp(arg,"--help")) { usage(argv[0]); return 0; }
        if (!strcmp(arg,"--seed") || !strcmp(arg,"--initial") || !strcmp(arg,"--steps")) {
            if (++i>=argc || !number(argv[i],&n)) goto bad;
            if (!strcmp(arg,"--seed")) seed=n;
            else if (!strcmp(arg,"--initial")) { if (n>SIZE_MAX) goto bad; initial=(size_t)n; }
            else { if (n>ULONG_MAX) goto bad; limit=(unsigned long)n; }
        } else if (!strcmp(arg,"--step")) step_mode=1;
        else if (!strcmp(arg,"--auto")) step_mode=0;
        else if (!strcmp(arg,"--verbose")) detail=1;
        else if (!strcmp(arg,"--diff")) detail=2;
        else if (!strcmp(arg,"--policy")) { if (++i>=argc || !*argv[i] || policy_file) goto bad; policy_file=argv[i]; }
        else if (!strcmp(arg,"--trace")) { if (++i>=argc || !*argv[i]) goto bad; trace=argv[i]; }
        else if (!strcmp(arg,"--show-state") || !strcmp(arg,"--show-actions") || !strcmp(arg,"--show-policy")) {
            if (mode || ++i>=argc || !number(argv[i],&n) || n>INT_MAX) goto bad;
            mode=arg; id=(StateId)n;
        } else if (!strcmp(arg,"--list-initials") || !strcmp(arg,"--stats")) { if (mode) goto bad; mode=arg; }
        else goto bad;
    }
    if(policy_file) {
        if(!csv_policy_load(policy_file)) return 2;
        external_policy=1; atexit(csv_policy_free);
    }
#ifdef BREIN_ENV_ONLY
    if(!mode && !external_policy) { fprintf(stderr,"Use --policy FILE with an environment-only export.\n"); return 2; }
#endif
    if (mode) {
        if (trace) goto bad;
        if (!strcmp(mode,"--stats")) { stats(); return 0; }
        if (!strcmp(mode,"--list-initials")) {
            for (size_t i=0;i<graph_initial_count;i++) { printf("Initial index %zu: ",i); print_state(graph_initial_states[i]); }
            return 0;
        }
        return inspect(mode,id);
    }
    Executor e; executor_seed(&e,seed);
    if (executor_reset(&e,initial)!=EXEC_OK) { fprintf(stderr,"Unknown initial index %zu (count=%zu)\n",initial,graph_initial_count); return 2; }
    FILE *f=NULL;
    if (trace) {
        f=fopen(trace,"wx");
        if (!f) { perror(trace); return 2; }
        fputs("step,seed,initial_index,state,action,logical_action,operation,parameters,probability,reward,cumulative_reward,next,status,source_valuation,destination_valuation\n",f);
    }
    printf("BRein standalone graph executor | initial=%d | seed=%" PRIu64
           " | states=%zu | actions=%zu | graph_closed=%d | prob_exhaustive=%d\n",e.state,seed,graph_state_count,graph_action_count,graph_closed,graph_prob_exhaustive);
    if (detail) print_state(e.state);
    double total=0; int code=3; const char *status="STEP_LIMIT";
    for (unsigned long i=0;i<limit;i++) {
        if (step_mode) {
            printf("Press Enter for next decision (q then Enter to quit): "); fflush(stdout);
            int c=getchar();
            if (c==EOF || c=='q') { code=0; status="USER_STOP"; break; }
            while (c!='\n' && c!=EOF) c=getchar();
        }
        StepResult r=replay_step(&e,detail);
        total+=r.reward;
        printf("step=%lu state=%d action=%d outcome=%s(%s) p=%.12g reward=%.12g next=%d status=%s\n",
               i+1,r.previous,r.action,r.operation?r.operation:"-",r.parameters?r.parameters:"",r.probability,r.reward,r.next,executor_status_name(r.status));
        if (detail==1) print_state(r.next);
        else if (detail==2) print_diff(r.previous,r.next);
        if (f) trace_row(f,i+1,&r,total,seed,initial);
        if (r.status!=EXEC_OK) { status=executor_status_name(r.status); code=r.status==EXEC_GOAL?0:1; break; }
    }
    if (code==3) printf("STEP_LIMIT after %lu steps\n",limit);
    if (detail || trace) printf("Summary: steps=%lu cumulative_reward=%.12g status=%s\n",e.steps,total,status);
    if (f) { int failed=ferror(f); if (fclose(f)!=0) failed=1; if (failed) { fprintf(stderr,"Trace write failed\n"); return 2; } }
    return code;
bad:
    fprintf(stderr,"Invalid arguments\n"); usage(argv[0]); return 2;
}
