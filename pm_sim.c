#include <stdio.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <semaphore.h>

typedef struct PCB Node;
int count = 1;
int done = 0;
FILE * snapF;
Node *head;
typedef struct
{
    int id;
    char *file;
} ThreadData;

struct PCB
{
    int pid;
    int ppid;
    char *state;
    char *exitStatus;
    Node *next;
    Node *child;
    Node *childNext;
    int waiting;
    sem_t x;
};
pthread_mutex_t m;
sem_t s;
sem_t sDone;
void* monitorThread(void *arg);
void wKill(int pid);
void wExit(int process, char status[]);
void wWait(int parent, int child);
int create(int end, int num, char line[]);
int subStringSize(int start, char line[]);
void wFork(int parent);
void *workerThread(void *arg);
void removeFromChildList(Node *parentNode, int childPid);

int main(int argc, char *argv[])
{
    snapF = fopen("snapshots.txt","a");
    Node *p1 = malloc(sizeof(Node));
    p1->pid = 1;
    p1->ppid = 0;
    p1->state = "RUNNING";
    p1->next = NULL;
    p1->exitStatus = "-";
    p1->waiting = 0;
    p1->child = NULL;
    p1->childNext = NULL;
    sem_init(&p1->x,0,0);
    head = p1;
    pthread_mutex_init(&m, NULL);
    sem_init(&s, 0, 0);
    sem_init(&sDone,0,0);
    pthread_t monitorT;
    pthread_t t[argc - 1];
    ThreadData data[argc - 1];
    pthread_create(&monitorT, NULL, monitorThread, &argc);
    for (int i = 0; i < argc - 1; i++)
    {
        data[i].id = i;
        data[i].file = argv[i + 1];
        pthread_create(&t[i], NULL, workerThread, &data[i]);
    }
    for (int i = 0; i < argc - 1; i++)
    {
        pthread_join(t[i], NULL);
    }
    done = 1;
    sem_post(&s);
    pthread_join(monitorT, NULL);
    pthread_mutex_destroy(&m);
    sem_destroy(&s);
    sem_destroy(&sDone);
    fclose(snapF);
}

void *workerThread(void *arg)
{
    ThreadData *data = (ThreadData *)arg;
    int id = data->id;
    char *fileName = data->file;
    FILE *fp = fopen(fileName, "r");
    if (fp == NULL)
    {
        perror("Cannot open\n");
        return NULL;
    }
    char line[20];
    while (fgets(line, sizeof(line), fp) != NULL)
    {

        if (line[0] == 'f')
        {
            int end = subStringSize(5, line);
            int parent = create(end, 5, line);
            pthread_mutex_lock(&m);
            printf("\n");
            fprintf(snapF,"\n");
            printf("Thread %d calls pm_fork %d\n",id,parent);
            fprintf(snapF,"Thread %d calls pm_fork %d\n",id,parent);
            wFork(parent);
            pthread_mutex_unlock(&m);
            sem_post(&s);
            sem_wait(&sDone);
        }
        else if (line[0] == 's')
        {
            int end = subStringSize(6, line);
            int duration = create(end, 6, line) * 1000;
            usleep(duration);
        }
        else if (line[0] == 'w')
        {
            int end = subStringSize(5, line);
            int parent = create(end, 5, line);
            int end2 = subStringSize(end + 1 + 5, line);
            int child = create(end2, end + 1 + 5, line);
            pthread_mutex_lock(&m);
            printf("\n");
            fprintf(snapF,"\n");
            printf("Thread %d calls pm_wait %d %d\n",id,parent,child);
            fprintf(snapF,"Thread %d calls pm_wait %d %d\n",id,parent,child);
            wWait(parent, child);
            pthread_mutex_unlock(&m);
            sem_post(&s);
            sem_wait(&sDone);
        }
        else if (line[0] == 'k')
        {
            int end = subStringSize(5, line);
            int process = create(end, 5, line);
            pthread_mutex_lock(&m);
            printf("\n");
            fprintf(snapF,"\n");
            printf("Thread %d calls pm_kill %d\n",id,process);
            fprintf(snapF,"Thread %d calls pm_kill %d\n",id,process);
            wKill(process);
            pthread_mutex_unlock(&m);
            sem_post(&s);
            sem_wait(&sDone);
        }
        else if (line[0] == 'e')
        {
            int end = subStringSize(5, line);
            int process = create(end, 5, line);
            int end2 = subStringSize(end + 1 + 5, line);
            char status[end2 + 1];
            strncpy(status, line + end + 1 + 5, end2);
            status[end2] = '\0';
            pthread_mutex_lock(&m);
            printf("\n");
            fprintf(snapF,"\n");
            printf("Thread %d calls pm_exit %d %s\n",id,process,status);
            fprintf(snapF,"Thread %d calls pm_exit %d %s\n",id,process,status);
            wExit(process, status);
            pthread_mutex_unlock(&m);
            sem_post(&s);
            sem_wait(&sDone);
        }
    }
    fclose(fp);
    return NULL;
}

void wFork(int parent)
{
    Node *process = malloc(sizeof(Node));
    count++;
    process->pid = count;
    process->ppid = parent;
    process->state = "RUNNING";
    process->next = NULL;
    process->exitStatus = "-";
    process->waiting = 0;
    process->child = NULL;
    process->childNext = NULL;
    sem_init(&process->x,0,0);
    Node *current;
    current = head;
    
    while (current->next != NULL)
    {
        current = current->next;
    }
    current->next = process;

    Node *parentNode = head;
    while(parentNode->pid != parent){
        parentNode = parentNode->next;
    }
    if(parentNode->child == NULL){
        parentNode->child = process;
    }
    else{
        Node *current2 = parentNode->child;
        while (current2->childNext!=NULL)
        {
            current2 = current2->childNext;
        }
        current2->childNext = process;
    }
}

int subStringSize(int start, char line[])
{
    int end = -1;
    for (int i = start; i < strlen(line); i++)
    {
        if (line[i] == ' ' || line[i] == '\n' || line[i] == '\0')
        {
            end = i;
            break;
        }
    }
    return (end - start);
}

int create(int end, int num, char line[])
{
    char sub[end + 1];
    strncpy(sub, line + num, end);
    sub[end] = '\0';
    int ans = atoi(sub);
    return ans;
}

void wWait(int parent, int child)
{
    Node *parentNode = head;
    while (parentNode->pid != parent)
    {
        parentNode = parentNode->next;
    }
    if (child == -1)
    {
        Node *current = head;
        Node *prev = NULL;
        int found = 0;
        while (current != NULL)
        {
            if (current->ppid == parent && strcmp(current->state, "ZOMBIE") == 0)
            {
                found = 1;
                break;
            }
            prev = current;
            current = current->next;
        }
        if (found != 0)
        {
            if(prev==NULL) head = current->next;
            else
            prev->next = current->next;
            removeFromChildList(parentNode,current->pid);
            free(current);
        }
        else
        {
            parentNode->state = "WAITING";
            parentNode->waiting = -1;
        }
    }
    else
    {
        Node *childNode = head;
        Node *prev = NULL;
        while (childNode->pid != child)
        {
            prev = childNode;
            childNode = childNode->next;
        }
        if (strcmp(childNode->state, "ZOMBIE") == 0)
        {
            if(prev == NULL) head = childNode->next;
            else
            prev->next = childNode->next;
            removeFromChildList(parentNode, childNode->pid);
            free(childNode);
        }
        else
        {
            parentNode->state = "WAITING";
            parentNode->waiting = child;
        }
    }
}
void wExit(int process, char status[])
{
    Node *child = head;
    Node *parent = head;
    Node *prev = NULL;
    while (child->pid != process)
    {
        prev = child;
        child = child->next;
    }
    while (parent->pid != child->ppid)
    {
        parent = parent->next;
    }
    if (strcmp(parent->state, "WAITING") == 0)
    {
        if (parent->waiting == -1 || parent->waiting == process)
        {
            if(prev == NULL) head = child->next;
            else
            prev->next = child->next;
            removeFromChildList(parent, child->pid);
            free(child);
            parent->state = "RUNNING";
            parent->waiting = 0;
        }
        else
        {
            child->exitStatus = strdup(status);
            child->state = "ZOMBIE";
        }
    }
    else
    {
        child->exitStatus = strdup(status);
        child->state = "ZOMBIE";
    }
}
void wKill(int pid)
{
    wExit(pid, "-");
}
void* monitorThread(void *arg)
{
    pthread_mutex_lock(&m);
    printf("Initial Process Table\n");
    fprintf(snapF, "Initial Process Table\n");
    printf("PID		PPID		STATE		EXIT_STATUS\n");
    fprintf(snapF,"PID		PPID		STATE		EXIT_STATUS\n");
    printf("----------------------------------------------------------\n");
    fprintf(snapF,"----------------------------------------------------------\n");
    printf("%d		%d      	        %s   	     %s\n", head->pid, head->ppid, head->state, head->exitStatus);
    fprintf(snapF,"%d		%d      	        %s   	     %s\n", head->pid, head->ppid, head->state, head->exitStatus);
    pthread_mutex_unlock(&m);
    while (1)
    {
        sem_wait(&s);
        pthread_mutex_lock(&m);
        if(done == 1){
            pthread_mutex_unlock(&m);
            break;
        }
        
        printf("PID		PPID		STATE		EXIT_STATUS\n");
        fprintf(snapF,"PID		PPID		STATE		EXIT_STATUS\n");
        printf("----------------------------------------------------------\n");
        fprintf(snapF,"----------------------------------------------------------\n");
        Node *current = head;
        while (current != NULL)
        {
            int pid = current->pid;
            int ppid = current->ppid;
            char *state = current->state;
            char *exitStatus = current->exitStatus;
            printf("%d		%d      	         %s   	     %s\n", pid, ppid, state, exitStatus);
            fprintf(snapF,"%d		%d      	         %s   	     %s\n", pid, ppid, state, exitStatus);
            current = current->next;
        }
        pthread_mutex_unlock(&m);
        sem_post(&sDone);
    }
    return NULL;
}
void removeFromChildList(Node *parentNode, int childPid)
{
    if (parentNode->child == NULL) return;
    if (parentNode->child->pid == childPid)
    {
        parentNode->child = parentNode->child->childNext;
        return;
    }
    Node *c = parentNode->child;
    while (c->childNext != NULL)
    {
        if (c->childNext->pid == childPid)
        {
            c->childNext = c->childNext->childNext;
            return;
        }
        c = c->childNext;
    }
}