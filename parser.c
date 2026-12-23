/* LL(1) parser assignment: FIRST/FOLLOW, table construction, and trace output.
 * Input grammar symbols must be whitespace-separated; @ denotes epsilon.
 * Compile: gcc -std=c11 -Wall -Wextra -O2 parser.c -o parser
 * Run:     ./parser input.txt output.txt
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SYM 64
#define MAX_NAME 32
#define MAX_PROD 128
#define MAX_RHS 32
#define MAX_TEST 64
#define MAX_TOKENS 128
#define EPS -1
#define END "$"

typedef struct { int lhs, n, rhs[MAX_RHS]; } Production;
static char names[MAX_SYM][MAX_NAME];
static int symbol_count, nt_count, is_nt[MAX_SYM];
static Production prod[MAX_PROD];
static int prod_count, first[MAX_SYM][MAX_SYM], follow[MAX_SYM][MAX_SYM];
static int table[MAX_SYM][MAX_SYM], conflict;

/* Map each grammar token to a stable integer used by sets and table cells. */
static int symbol_id(const char *s) {
    for (int i=0;i<symbol_count;i++) if (!strcmp(names[i],s)) return i;
    if (symbol_count>=MAX_SYM) { fprintf(stderr,"Too many symbols.\n"); exit(1); }
    snprintf(names[symbol_count],MAX_NAME,"%s",s);
    return symbol_count++;
}
/* Add a terminal to a set; return 1 only when the set changes. */
static int add(int set[MAX_SYM], int value) {
    if (value<0 || set[value]) return 0;
    set[value]=1; return 1;
}
/* FIRST(sequence), with epsilon stored separately in the final set slot. */
static int first_sequence(const int *seq,int n,int out[MAX_SYM]) {
    int nullable=1;
    if (n==1 && seq[0]==EPS) { out[MAX_SYM-1]=1; return 1; }
    for(int i=0;i<n;i++) {
        int s=seq[i];
        if(s==EPS) { out[MAX_SYM-1]=1; return 1; }
        if(!is_nt[s]) { out[s]=1; nullable=0; break; }
        for(int t=0;t<symbol_count;t++) if(first[s][t]) out[t]=1;
        if(!first[s][MAX_SYM-1]) { nullable=0; break; }
    }
    if(nullable) out[MAX_SYM-1]=1;
    return nullable;
}
/* Read grammar and test cases; comments and blank lines are ignored. */
static int read_input(const char *path,int *start,int tests[MAX_TEST][MAX_TOKENS],int lens[MAX_TEST],int *test_count) {
    FILE *f=fopen(path,"r"); char line[2048],lhsname[MAX_NAME]; int stage=0,decl=0,seen=0,expected_tests=0;
    if(!f){perror(path);return 0;}
    while(fgets(line,sizeof line,f)) {
        char *p=line; while(isspace((unsigned char)*p))p++;
        if(!*p||*p=='#')continue;
        if(stage==0){sscanf(p,"%31s",lhsname);*start=symbol_id(lhsname);stage=1;continue;}
        if(stage==1){decl=atoi(p);stage=2;continue;}
        if(stage==2 && seen<decl) {
            char *arrow=strstr(p,"->"),*save=NULL; int id,n;
            if(!arrow){fprintf(stderr,"Bad production line.\n");fclose(f);return 0;}
            *arrow=0; sscanf(p,"%31s",lhsname); id=symbol_id(lhsname); is_nt[id]=1;
            char rhsline[2048]; snprintf(rhsline,sizeof rhsline,"%s",arrow+2);
            for(char *alt=strtok_r(rhsline,"|",&save);alt;alt=strtok_r(NULL,"|",&save)) {
                char *rs=NULL; Production *q=&prod[prod_count++]; q->lhs=id;q->n=0;
                for(char *w=strtok_r(alt," \t\r\n",&rs);w;w=strtok_r(NULL," \t\r\n",&rs)) {
                    if(!strcmp(w,"@"))q->rhs[q->n++]=EPS; else q->rhs[q->n++]=symbol_id(w);
                    if(q->n>=MAX_RHS){fprintf(stderr,"RHS too long.\n");fclose(f);return 0;}
                }
                if(!q->n){fprintf(stderr,"Empty alternative; use @.\n");fclose(f);return 0;}
                if(prod_count>=MAX_PROD){fprintf(stderr,"Too many productions.\n");fclose(f);return 0;}
            }
            seen++; if(seen==decl)stage=3; continue;
        }
        if(stage==3){expected_tests=atoi(p);*test_count=0;stage=4;continue;}
        if(stage==4 && *test_count<expected_tests && *test_count<MAX_TEST) {
            int k=*test_count; lens[k]=0; char *save=NULL;
            for(char *w=strtok_r(p," \t\r\n",&save);w;w=strtok_r(NULL," \t\r\n",&save)) tests[k][lens[k]++]=symbol_id(w);
            (*test_count)++; continue;
        }
    }
    fclose(f); nt_count=0; for(int i=0;i<symbol_count;i++)if(is_nt[i])nt_count++;
    if(!is_nt[*start]){fprintf(stderr,"Start symbol needs a production.\n");return 0;}
    return 1;
}
/* Fixed-point FIRST: apply every production repeatedly until stable. */
static void compute_first(void) {
    int changed=1; while(changed){changed=0;
        for(int p=0;p<prod_count;p++){int tmp[MAX_SYM]={0};first_sequence(prod[p].rhs,prod[p].n,tmp);
            for(int t=0;t<MAX_SYM;t++)if(tmp[t])changed|=add(first[prod[p].lhs],t);}
    }
}
/* Fixed-point FOLLOW: suffix FIRST plus FOLLOW(lhs) when suffix is nullable. */
static void compute_follow(int start) {
    int end=symbol_id(END),changed=1; add(follow[start],end);
    while(changed){changed=0;
        for(int p=0;p<prod_count;p++)for(int i=0;i<prod[p].n;i++){
            int b=prod[p].rhs[i]; if(b<0||!is_nt[b])continue;
            int tmp[MAX_SYM]={0}; first_sequence(prod[p].rhs+i+1,prod[p].n-i-1,tmp);
            for(int t=0;t<symbol_count;t++)if(tmp[t])changed|=add(follow[b],t);
            if(tmp[MAX_SYM-1])for(int t=0;t<symbol_count;t++)if(follow[prod[p].lhs][t])changed|=add(follow[b],t);
        }
    }
}
/* Build M[A,a], marking a conflict if two productions occupy one cell. */
static void build_table(void) {
    for(int p=0;p<prod_count;p++){int tmp[MAX_SYM]={0};first_sequence(prod[p].rhs,prod[p].n,tmp);int a=prod[p].lhs;
        for(int t=0;t<symbol_count;t++)if(tmp[t]|| (tmp[MAX_SYM-1]&&follow[a][t])){
            if(table[a][t]>=0)conflict=1;else table[a][t]=p;}}
}
static void set_print(FILE *o,int set[MAX_SYM]) {
    int comma=0;fprintf(o,"{ ");for(int t=0;t<symbol_count;t++)if(set[t]){fprintf(o,"%s%s",comma?", ":"",names[t]);comma=1;}
    if(set[MAX_SYM-1])fprintf(o,"%s@",comma?", ":"");fprintf(o," }");
}
/* Predictive stack simulation, writing every configuration and action. */
static void parse_test(FILE *o,int *input,int len,int start) {
    int stack[MAX_TOKENS+MAX_RHS],top=0,pos=0; stack[top++]=symbol_id(END);stack[top++]=start;
    int steps=0;while(steps++<1000){int look=pos<len?input[pos]:symbol_id(END),x=stack[top-1];
        fprintf(o,"  %4d |",steps);for(int j=top-1;j>=0;j--)fprintf(o," %s",names[stack[j]]);
        fprintf(o," | ");for(int j=pos;j<len;j++)fprintf(o,"%s ",names[input[j]]);fprintf(o,"%s | ",names[symbol_id(END)]);
        if(x==symbol_id(END)&&look==x){fprintf(o,"ACCEPT\n  RESULT: ACCEPTED\n");return;}
        if(!is_nt[x]){if(x==look){fprintf(o,"Match %s; pop and advance\n",names[x]);top--;pos++;continue;}
            fprintf(o,"REJECT: terminal mismatch\n  RESULT: REJECTED\n");return;}
        int p=table[x][look];if(p<0){fprintf(o,"REJECT: M[%s,%s] is empty\n  RESULT: REJECTED\n",names[x],names[look]);return;}
        fprintf(o,"Use %s ->",names[x]);for(int j=0;j<prod[p].n;j++)fprintf(o," %s",prod[p].rhs[j]<0?"@":names[prod[p].rhs[j]]);fprintf(o,"\n");
        top--;if(!(prod[p].n==1&&prod[p].rhs[0]==EPS))for(int j=prod[p].n-1;j>=0;j--)stack[top++]=prod[p].rhs[j];
    }fprintf(o,"  REJECT: step limit reached\n  RESULT: REJECTED\n");
}
int main(int argc,char **argv) {
    if(argc!=3){fprintf(stderr,"Usage: %s input.txt output.txt\n",argv[0]);return 2;}
    for(int i=0;i<MAX_SYM;i++)for(int j=0;j<MAX_SYM;j++)table[i][j]=-1;
    int start,tests[MAX_TEST][MAX_TOKENS],lens[MAX_TEST],test_count=0;
    if(!read_input(argv[1],&start,tests,lens,&test_count))return 1;
    compute_first();compute_follow(start);build_table();FILE *o=fopen(argv[2],"w");if(!o){perror(argv[2]);return 1;}
    fprintf(o,"LL(1) PARSER — DETAILED OUTPUT\nStart symbol: %s\n\nPRODUCTIONS\n",names[start]);
    for(int p=0;p<prod_count;p++){fprintf(o,"  %d. %s ->",p+1,names[prod[p].lhs]);for(int j=0;j<prod[p].n;j++)fprintf(o," %s",prod[p].rhs[j]<0?"@":names[prod[p].rhs[j]]);fprintf(o,"\n");}
    fprintf(o,"\nFIRST SETS\n");for(int i=0;i<symbol_count;i++)if(is_nt[i]){fprintf(o,"  FIRST(%s) = ",names[i]);set_print(o,first[i]);fprintf(o,"\n");}
    fprintf(o,"\nFOLLOW SETS\n");for(int i=0;i<symbol_count;i++)if(is_nt[i]){fprintf(o,"  FOLLOW(%s) = ",names[i]);set_print(o,follow[i]);fprintf(o,"\n");}
    fprintf(o,"\nPREDICTIVE PARSING TABLE (— means empty)\n  NT");for(int t=0;t<symbol_count;t++)if(!is_nt[t])fprintf(o," | %s",names[t]);fprintf(o,"\n");
    for(int i=0;i<symbol_count;i++)if(is_nt[i]){fprintf(o,"  %s",names[i]);for(int t=0;t<symbol_count;t++)if(!is_nt[t]){fprintf(o," | ");int p=table[i][t];if(p<0)fprintf(o,"—");else{fprintf(o,"%s ->",names[i]);for(int j=0;j<prod[p].n;j++)fprintf(o," %s",prod[p].rhs[j]<0?"@":names[prod[p].rhs[j]]);}}fprintf(o,"\n");}
    fprintf(o,"\nGRAMMAR CHECK: %s\n\nPARSING TRACES\n",conflict?"NOT LL(1): conflicting table cells":"No conflicts; grammar is LL(1)");
    for(int k=0;k<test_count;k++){fprintf(o,"\nTest %d: ",k+1);for(int j=0;j<lens[k];j++)fprintf(o,"%s ",names[tests[k][j]]);if(!lens[k])fprintf(o,"(empty)");fprintf(o,"\n  Step | Stack (top at right) | Remaining input | Action\n");
        if(conflict)fprintf(o,"  REJECTED: deterministic table has conflicts\n");else parse_test(o,tests[k],lens[k],start);}
    fclose(o);printf("Wrote detailed output to %s\n",argv[2]);return 0;
}
