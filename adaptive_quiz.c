// adaptive_quiz.c (with field/subject selection)
// Build: gcc adaptive_quiz.c -o adaptive_quiz  (Windows MinGW or Linux)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>

#define MAXQ 1024
#define MAXSTR 256
#define SAVEFILE "progress.dat"
#define CSVFILE  "questions_ascii_128.csv"


typedef struct {
    int id;
    char topic[32];
    int difficulty; // 1..3
    char question[MAXSTR];
    char A[MAXSTR], B[MAXSTR], C[MAXSTR], D[MAXSTR];
    char correct; // 'A'..'D'
    int asked;    // session flag
} Q;

typedef struct {
    char topic[32];
    double skill;   // starts at 1000; goes up/down
    int seen;       // how many answered in this topic
} TopicSkill;

static Q bank[MAXQ];
static int qcount = 0;

static TopicSkill skills[128];
static int scount = 0;

static char selectedTopic[32] = "ALL";

// ---------- utils ----------
static char *trim(char *s){
    if(!s) return s;
    while(*s==' '||*s=='\t') s++;
    size_t n=strlen(s);
    while(n && (s[n-1]==' '||s[n-1]=='\t'||s[n-1]=='\n'||s[n-1]=='\r')) s[--n]='\0';
    if(n>=2 && s[0]=='"' && s[n-1]=='"'){ s[n-1]='\0'; s++; }
    return s;
}

static TopicSkill* get_skill(const char* topic){
    for(int i=0;i<scount;i++) if(strcmp(skills[i].topic, topic)==0) return &skills[i];
    strcpy(skills[scount].topic, topic);
    skills[scount].skill = 1000.0;
    skills[scount].seen = 0;
    return &skills[scount++];
}

static int load_progress(void){
    FILE *f=fopen(SAVEFILE,"rb");
    if(!f) return 0;
    fread(&scount,sizeof(int),1,f);
    if(scount<0||scount>128){ fclose(f); scount=0; return 0; }
    fread(skills,sizeof(TopicSkill),scount,f);
    fclose(f);
    return 1;
}
static void save_progress(void){
    FILE *f=fopen(SAVEFILE,"wb");
    if(!f) return;
    fwrite(&scount,sizeof(int),1,f);
    fwrite(skills,sizeof(TopicSkill),scount,f);
    fclose(f);
}

// ---------- CSV ----------
static int parse_csv_line(char *line, char *out[], int maxcols){
    int count=0,inq=0; char *p=line;
    out[count++]=p;
    for(; *p && count<maxcols; p++){
        if(*p=='"') inq=!inq;
        else if(*p==',' && !inq){ *p='\0'; out[count++]=p+1; }
    }
    return count;
}

static int load_csv(const char *path){
    FILE *f=fopen(path,"r");
    if(!f){ printf("Could not open %s\n", path); return 0; }
    char buf[1024];
    if(!fgets(buf,sizeof(buf),f)){ fclose(f); return 0; } // header

    while(fgets(buf,sizeof(buf),f) && qcount<MAXQ){
        char *cols[10]={0};
        int n=parse_csv_line(buf,cols,10);
        if(n<9) continue;
        Q *q=&bank[qcount];
        q->id=atoi(trim(cols[0]));
        strncpy(q->topic,trim(cols[1]),sizeof(q->topic)-1);
        q->difficulty=atoi(trim(cols[2]));
        strncpy(q->question,trim(cols[3]),sizeof(q->question)-1);
        strncpy(q->A,trim(cols[4]),sizeof(q->A)-1);
        strncpy(q->B,trim(cols[5]),sizeof(q->B)-1);
        strncpy(q->C,trim(cols[6]),sizeof(q->C)-1);
        strncpy(q->D,trim(cols[7]),sizeof(q->D)-1);
        q->correct=toupper(*trim(cols[8]));
        q->asked=0;
        qcount++;
        get_skill(q->topic);
    }
    fclose(f);
    return qcount;
}

// ---------- adaptive selection ----------
static int is_topic_allowed(const char* topic){
    return (strcmp(selectedTopic,"ALL")==0) || (strcmp(topic,selectedTopic)==0);
}

static int pick_question(){
    // pick best topic among allowed topics
    int bestTopic=-1; double bestScore=1e18;
    for(int i=0;i<scount;i++){
        if(!is_topic_allowed(skills[i].topic)) continue;
        double s=skills[i].skill - 3.0*skills[i].seen;
        if(s<bestScore){ bestScore=s; bestTopic=i; }
    }
    if(bestTopic<0) return -1;

    double sk=skills[bestTopic].skill;
    int target=(sk<950)?1:((sk<1100)?2:3);

    int pick=-1, bestDiff=99;
    for(int i=0;i<qcount;i++){
        if(bank[i].asked) continue;
        if(!is_topic_allowed(bank[i].topic)) continue;
        if(strcmp(bank[i].topic,skills[bestTopic].topic)!=0) continue;
        int d=abs(bank[i].difficulty - target);
        if(d<bestDiff){ bestDiff=d; pick=i; }
    }
    if(pick==-1){
        for(int i=0;i<qcount;i++)
            if(!bank[i].asked && is_topic_allowed(bank[i].topic)){ pick=i; break; }
    }
    return pick;
}

static void update_skill(const char* topic, int correct, int difficulty){
    TopicSkill *ts=get_skill(topic);
    double K=24.0;
    double expected=0.5 + 0.15*(difficulty-2);
    if(expected<0.2) expected=0.2; if(expected>0.8) expected=0.8;
    double outcome=correct?1.0:0.0;
    ts->skill += K*(outcome-expected);
    if(ts->skill<800) ts->skill=800;
    if(ts->skill>1200) ts->skill=1200;
    ts->seen++;
}

static void line(){ puts("------------------------------------------------------------"); }

static void choose_topic(){
    printf("Available fields:\n");
    for(int i=0;i<scount;i++){
        printf("  %d) %s\n", i+1, skills[i].topic);
    }
    printf("Type number to choose a field, or type ALL for all fields.\n> ");
    char buf[32]={0}; if(!fgets(buf,sizeof(buf),stdin)) return;
    if(strncasecmp(buf,"ALL",3)==0){ strcpy(selectedTopic,"ALL"); return; }
    int n=atoi(buf);
    if(n>=1 && n<=scount){
        strcpy(selectedTopic, skills[n-1].topic);
    }else{
        printf("Invalid choice. Defaulting to ALL.\n");
        strcpy(selectedTopic,"ALL");
    }
}

int main(void){
    srand((unsigned)time(NULL));
    printf("Adaptive Quiz Tutor (C)\n");
    printf("Choose your field - Personalized & Adaptive\n");
    line();

    if(!load_csv(CSVFILE)){
        printf("No questions loaded. Ensure %s exists.\n", CSVFILE);
        return 1;
    }
    load_progress();

    choose_topic();
    line();
    if(strcmp(selectedTopic,"ALL")==0) printf("Mode: All fields\n");
    else printf("Mode: %s\n", selectedTopic);
    line();

    int totalAsked=0, correctCnt=0;
    for(;;){
        int idx=pick_question();
        if(idx<0){ printf("No more questions in this mode.\n"); break; }
        Q *q=&bank[idx];
        q->asked=1; totalAsked++;

        printf("[Topic: %s] (Level %d)\n", q->topic, q->difficulty);
        printf("%s\n", q->question);
        printf("A) %s\nB) %s\nC) %s\nD) %s\n", q->A,q->B,q->C,q->D);
        printf("Your answer (A/B/C/D or Q to quit): ");
        char ans[16]={0}; if(!fgets(ans,sizeof(ans),stdin)) break;
        char ch=toupper(ans[0]);
        if(ch=='Q'){ puts("\nGoodbye!"); break; }
        int ok=(ch==q->correct);
        if(ok){ puts("✅ Correct!\n"); correctCnt++; }
        else { printf("❌ Wrong. Correct is %c.\n\n", q->correct); }

        update_skill(q->topic, ok, q->difficulty);

        if(totalAsked%3==0){
            line();
            printf("Progress: %d asked, %d correct (%.0f%%)\n",
                   totalAsked, correctCnt,
                   totalAsked? (100.0*correctCnt/totalAsked):0.0);
            printf("Skills (all topics):\n");
            for(int i=0;i<scount;i++){
                printf(" - %-12s skill=%4.0f seen=%d\n",
                       skills[i].topic, skills[i].skill, skills[i].seen);
            }
            line();
        }
    }

    save_progress();
    printf("Session saved to %s.\n", SAVEFILE);
    return 0;
}
