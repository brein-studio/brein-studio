#include "csv_policy.h"
#include "graph_fingerprint.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <errno.h>
#include <limits.h>
static ActionId *choices;
static size_t *offsets;
void csv_policy_free(void) { free(choices); free(offsets); choices=NULL; offsets=NULL; }
size_t csv_policy_candidates(StateId state,const ActionId **actions) {
    if(actions) *actions=NULL;
    if(!offsets || !graph_find_state(state)) return 0;
    size_t n=offsets[state+1]-offsets[state];
    if(actions && n) *actions=choices+offsets[state];
    return n;
}
static int integer(char *s,int *out) {
    if(!*s) return 0;
    for(char *p=s;*p;p++) if(*p<'0'||*p>'9') return 0;
    char *end; errno=0; long v=strtol(s,&end,10);
    if(errno||*end||v>INT_MAX) return 0;
    *out=(int)v; return 1;
}
static int line(FILE *f,char *s,size_t n) {
    if(!fgets(s,(int)n,f)) return feof(f)?0:-1;
    size_t len=strlen(s);
    if(len && s[len-1]=='\n') s[--len]=0;
    else if(!feof(f)) return -1;
    if(len && s[len-1]=='\r') s[--len]=0;
    return 1;
}
int csv_policy_load(const char *path) {
    FILE *f=fopen(path,"r"); if(!f){perror(path);return 0;}
    size_t n=graph_action_count?graph_action_count:1;
    double *q=calloc(n,sizeof *q); unsigned char *seen=calloc(n,1),*greedy=calloc(n,1);
    char buf[1024]; int ok=0,rc; size_t row=1,k=0;
    csv_policy_free();
    choices=calloc(n,sizeof *choices); offsets=calloc(graph_state_count+1,sizeof *offsets);
    if(!q||!seen||!greedy||!choices||!offsets) goto done;
    if(line(f,buf,sizeof buf)!=1) goto done;
    if(!strncmp(buf,"# graph_sha256=",15)) {
        if(strcmp(buf+15,BREIN_GRAPH_SHA256)) { fprintf(stderr,"Policy graph fingerprint mismatch\n");goto done; }
        if(line(f,buf,sizeof buf)!=1)goto done;
    } else fprintf(stderr,"Warning: legacy CSV without graph fingerprint; use only with its original export.\n");
    if(strcmp(buf,"state,action,q_value,greedy"))goto done;
    while((rc=line(f,buf,sizeof buf))==1) {
        row++; char *fields[4]={buf,NULL,NULL,NULL};
        for(int i=1;i<4;i++){char *p=strchr(fields[i-1],',');if(!p)goto done;*p=0;fields[i]=p+1;}
        int s,a,g; char *end; errno=0; double v=strtod(fields[2],&end);
        if(errno==ERANGE && !isfinite(v)) goto done;
        if(end==fields[2]||*end||!isfinite(v)||!integer(fields[0],&s)||!integer(fields[1],&a)||!integer(fields[3],&g)||g>1)goto done;
        const BState *st=graph_find_state(s);
        if(!st||st->goal||st->deadlock||!graph_find_action(s,a)||seen[a])goto done;
        seen[a]=1; q[a]=v; greedy[a]=(unsigned char)g;
    }
    if(rc<0)goto done;
    for(size_t i=0;i<graph_state_count;i++) {
        const BState *s=&graph_states[i]; offsets[i]=k;
        if(s->goal||s->deadlock)continue;
        double max=-INFINITY;
        for(size_t j=0;j<s->action_count;j++){ActionId a=graph_actions[s->action_first+j].id;if(!seen[a])goto done;if(q[a]>max)max=q[a];}
        for(size_t j=0;j<s->action_count;j++){ActionId a=graph_actions[s->action_first+j].id;if(greedy[a]!=(q[a]==max))goto done;if(greedy[a])choices[k++]=a;}
    }
    offsets[graph_state_count]=k; ok=1;
done:
    fclose(f);free(q);free(seen);free(greedy);
    if(!ok){fprintf(stderr,"Invalid or incomplete policy CSV: %s (near row %zu)\n",path,row);csv_policy_free();}
    return ok;
}
