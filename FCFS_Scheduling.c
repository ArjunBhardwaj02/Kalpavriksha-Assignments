#include<stdio.h>
#include<stdlib.h>
#include<string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

typedef enum{
    READY,
    RUNNING,
    WAITING,
    TERMINATED
}ProcessState;

#define HASH_SIZE 101

typedef struct PCB{
    int pid;
    char name[50];

    int burstTime;
    int remainingTime;

    int ioStart;
    int ioDuration;
    int ioRemaining;

    int executedTime;
    int completionTime;
    int waitingTime;

    int ioDone;
    int inputOrder;
    ProcessState state;

    struct PCB *next;
}PCB;

typedef struct Queue{
    PCB *head;
    PCB *tail;
    int size;
}Queue;

typedef struct HashNode{
    int pid;
    PCB *process;
    struct HashNode *next;
}HashNode;

typedef struct HashMap{
    HashNode **table;
    int capacity;
    int size;
}HashMap;

typedef struct KillEvent{
    int pid;
    int killTime;
    struct KillEvent *next;
}KillEvent;

typedef struct scheduler{
    HashMap *processMap;

    Queue *readyQueue;
    Queue *waitingQueue;
    Queue *terminatedQueue;

    PCB *runningProcess;

    KillEvent *killHead;

    int nextOrder;

    int currentTime;
}Scheduler;

void initializeQueue(Queue *q){
    if(q == NULL)return;
    q->head = NULL;
    q->size = 0;
    q->tail = NULL;
}

int isEmpty(Queue *q){
    if(q == NULL)return 0;
    return q->size == 0 ? 1 : 0;
}

int enqueue(Queue *q, PCB *p){
    if(q == NULL || p == NULL)return 0;

    p->next = NULL;

    if(q->head == NULL){
        //first insertion
        q->head = p;
        q->tail = p;
    }else{
        q->tail->next = p;
        q->tail = q->tail->next;
    }
    q->size++;
    return 1;
}

PCB *dequeue(Queue *q){
    if(q == NULL || q->head == NULL)return NULL;

    if(q->head->next == NULL){
        //only one node
        PCB *p = q->head;
        q->head = NULL;
        q->tail = NULL;
        p->next = NULL;
        q->size--;
        return p;
    }else{
        PCB *p = q->head;
        q->head = q->head->next;
        p->next = NULL;
        q->size--;
        return p;
    }
    return NULL;
}

//remove any specifc PCB from anywhere
int removeProcess(Queue *q, PCB *p){
    if(q == NULL || p== NULL || q->head == NULL)return 0;

    PCB *curr = q->head;
    PCB *prev = NULL;

    while(curr){
        if(curr == p)break;
        prev = curr;
        curr = curr->next;
    }

    if(curr == NULL)return 0;

    if(prev == NULL){
        //at head
        q->head = q->head->next;
        if(q->head == NULL){
            //only one node
            q->tail = NULL;
        }
    }else{
        prev->next = curr->next;
        if(curr == q->tail)q->tail = prev;
    }
    
    curr->next = NULL;
    q->size--;
    return 1;
}

void displayQueue(Queue *q){
    if(q == NULL || q->head == NULL)return;

    const char *states[] = {
        "READY",
        "RUNNING",
        "WAITING",
        "TERMINATED"
    };

    PCB *curr = q->head;
    while(curr){
        printf("\nPID: %d | Name: %s | state: %s", curr->pid,curr->name,states[curr->state]);

        curr = curr->next;
    }
}

HashMap *initializeHashMap(int capacity){
    if(capacity <= 0)return NULL;

    HashMap *h = malloc(sizeof(*h));
    if(h == NULL)return NULL;

    h->table = malloc(capacity * sizeof(*(h->table)));
    if(h->table == NULL){
        free(h);
        return NULL;
    }

    for(int i=0;i<capacity;i++){
        *(h->table + i) = NULL;
    }

    h->size = 0;
    h->capacity = capacity;

    return h;
}

int hashFunction(int pid, int capacity){
    if(capacity <=0 || pid <=0)return -1;

    int i = ((pid % HASH_SIZE) + HASH_SIZE) % HASH_SIZE;

    int idx = i % capacity;

    return idx;
}

int insertHashMap(HashMap *h , PCB *p){
    if(h == NULL || p == NULL)return 0;

    int idx = hashFunction(p->pid, h->capacity);
    if(idx == -1)return 0;

    //search if already exist
    HashNode *curr = *(h->table + idx);
    while(curr){
        if(curr->pid == p->pid)return 0;

        curr = curr->next;
    }

    HashNode *newNode = malloc(sizeof(*newNode));
    if(newNode == NULL)return 0;

    newNode->pid = p->pid;
    newNode->process = p;

    newNode->next = *(h->table + idx);
    *(h->table + idx) = newNode;

    h->size++;

    return 1;
}

PCB *searchHashMap(HashMap *h, int pid){
    if(h == NULL || pid <= 0)return NULL;

    int idx = hashFunction(pid, h->capacity);
    if(idx == -1)return NULL;

    HashNode *curr = *(h->table + idx);

    while(curr){
        if(curr ->pid == pid)return curr->process;

        curr = curr->next;
    }

    return NULL;
}

int deleteHashMap(HashMap *h, int pid){
    if(h == NULL || pid <= 0)return 0;

    int idx = hashFunction(pid, h->capacity);
    if(idx == -1)return 0;

    HashNode *curr = *(h->table + idx);
    HashNode *prev = NULL;

    while(curr){
        if(curr->pid == pid){
            if(prev == NULL){
                *(h->table + idx) = curr->next;
                curr->next = NULL;
            }else{
                prev->next = curr->next;
                curr->next = NULL;
            }
            free(curr);
            h->size--;

            return 1;
        }
        prev = curr;
        curr = curr->next;
    }

    return 0;
}

void destroyHashMap(HashMap *h) {
    if (h == NULL) return;

    for (int i = 0; i < h->capacity; i++) {
        HashNode *curr = *(h->table + i);

        while (curr) {
            HashNode *temp = curr;
            curr = curr->next;
            free(temp);
        }
    }

    free(h->table);
    free(h);
}

Scheduler *initializeScheduler(int hashCapacity){
    if(hashCapacity <= 0)return NULL;

    Scheduler *s = malloc(sizeof((*s)));
    if(s == NULL)return NULL;

    s->currentTime =0;
    s->nextOrder = 0;
    s->killHead = NULL;
    s->runningProcess = NULL;

    s->processMap = NULL;
    s->readyQueue = NULL;
    s->waitingQueue = NULL;
    s->terminatedQueue = NULL;

    s->processMap = initializeHashMap(hashCapacity);
    if(s->processMap == NULL){
        free(s);
        return NULL;
    }

    s->readyQueue = malloc(sizeof(*(s->readyQueue)));
    if (s->readyQueue == NULL) {
        destroyHashMap(s->processMap);
        free(s->readyQueue);
        free(s->waitingQueue);
        free(s->terminatedQueue);
        free(s);

        return NULL;
    }
    initializeQueue(s->readyQueue);

    s->waitingQueue = malloc(sizeof(*(s->waitingQueue)));
    if (s->waitingQueue == NULL) {
        destroyHashMap(s->processMap);
        free(s->readyQueue);
        free(s->waitingQueue);
        free(s->terminatedQueue);
        free(s);

        return NULL;
    }
    initializeQueue(s->waitingQueue);

    s->terminatedQueue = malloc(sizeof(*(s->terminatedQueue)));
    if (s->terminatedQueue == NULL) {
        destroyHashMap(s->processMap);
        free(s->readyQueue);
        free(s->waitingQueue);
        free(s->terminatedQueue);
        free(s);

        return NULL;
    }
    initializeQueue(s->terminatedQueue);

    return s;
}

void destroyScheduler(Scheduler *s) {
    if (s == NULL) return;

    // Free all PCBs using the HashMap
    if (s->processMap != NULL) {
        for (int i = 0; i < s->processMap->capacity; i++) {
            HashNode *curr = *(s->processMap->table + i);

            while (curr) {
                PCB *p = curr->process;
                if (p != NULL) free(p);

                curr = curr->next;
            }
        }

        destroyHashMap(s->processMap);
    }

    free(s->readyQueue);
    free(s->waitingQueue);
    free(s->terminatedQueue);

    // Free pending KILL events
    KillEvent *curr = s->killHead;
    while (curr) {
        KillEvent *temp = curr;
        curr = curr->next;
        free(temp);
    }

    free(s);
}

PCB *createProcess(int pid, const char *name, int burstTime, int ioStart, int ioDuration) {
    if (pid <= 0 || name == NULL || burstTime <= 0 ||
        ioStart < 0 || ioDuration < 0 ||
        (ioDuration > 0 && (ioStart <= 0 || ioStart >= burstTime)) ||
        strlen(name) >= sizeof(((PCB *)0)->name)) {
        return NULL;
    }

    PCB *p = malloc(sizeof(*p));
    if (p == NULL) return NULL;

    p->pid = pid;
    strcpy(p->name, name);

    p->burstTime = burstTime;
    p->remainingTime = burstTime;

    p->ioStart = ioStart;
    p->ioDuration = ioDuration;
    p->ioRemaining = ioDuration;

    p->executedTime = 0;
    p->completionTime = -1;
    p->waitingTime = 0;

    p->ioDone = 0;
    p->state = READY;

    p->next = NULL;

    return p;
}

int addProcess(Scheduler *s, int pid, const char *name, int burstTime, int ioStart, int ioDuration){
      if (s == NULL || pid <= 0 || name == NULL || burstTime <= 0 ||
        ioStart < 0 || ioDuration < 0 ||
        (ioDuration > 0 && ioStart >= burstTime) ||
        strlen(name) >= sizeof(((PCB *)0)->name)) {
        return 0;
    }

    PCB *p = createProcess(pid,name,burstTime,ioStart,ioDuration);
    if(p == NULL)return 0;
    if(s->processMap == NULL || s->readyQueue == NULL){
        free(p);
        return 0;
    }

    HashMap *h = s->processMap;

    int a = insertHashMap(h,p);
    if(!a){
        free(p);
        return 0;
    }

    int b = enqueue(s->readyQueue,p);
    if(!b){
        deleteHashMap(h,p->pid);
        free(p);
        return 0;
    }

    p->inputOrder = s->nextOrder++;

    return 1;
}

PCB *getProcess(Scheduler *s, int pid){
    if(s == NULL || pid <= 0 || s->processMap == NULL)return NULL;

    return searchHashMap(s->processMap,pid);
}

KillEvent *createKillEvent(int pid, int killTime) {
    if (pid <= 0 || killTime < 0) return NULL;

    KillEvent *k = malloc(sizeof(*k));
    if (k == NULL) return NULL;

    k->pid = pid;
    k->killTime = killTime;
    k->next = NULL;

    return k;
}

int addKillEvent(Scheduler *s, int pid, int killTime) {
    if (s == NULL || pid <= 0 || killTime < 0) return 0;

    KillEvent *newEvent = createKillEvent(pid, killTime);
    if (newEvent == NULL) return 0;

    KillEvent *curr = s->killHead;
    KillEvent *prev = NULL;

    // Find the correct position (stable ordering for equal times)
    while (curr && curr->killTime <= killTime) {
        prev = curr;
        curr = curr->next;
    }

    if (prev == NULL) {
        // Insert at head
        newEvent->next = s->killHead;
        s->killHead = newEvent;
    } else {
        // Insert after prev
        newEvent->next = curr;
        prev->next = newEvent;
    }

    return 1;
}

int removeKillEvents(Scheduler *s, int pid) {
    if (s == NULL || pid <= 0) return 0;

    KillEvent *curr = s->killHead;
    KillEvent *prev = NULL;
    int count = 0;

    while (curr) {
        if (curr->pid == pid) {
            KillEvent *temp = curr;

            if (prev == NULL) {
                s->killHead = curr->next;
            } else {
                prev->next = curr->next;
            }

            curr = curr->next;
            free(temp);
            count++;
        } else {
            prev = curr;
            curr = curr->next;
        }
    }

    return count;
}

int moveToTerminated(Scheduler *s, PCB *p, int completionTime) {
    if (s == NULL || p == NULL || s->terminatedQueue == NULL)
        return 0;

    p->state = TERMINATED;
    p->completionTime = completionTime;

    return enqueue(s->terminatedQueue, p);
}

void handleKillEvents(Scheduler *s) {
    if (s == NULL) return;

    while (s->killHead && s->killHead->killTime <= s->currentTime) {
        KillEvent *event = s->killHead;

        s->killHead = event->next;

        int pid = event->pid;
        free(event);

        PCB *p = getProcess(s, pid);

        if (p == NULL || p->state == TERMINATED)
            continue;

        if (p->state == READY) {
            removeProcess(s->readyQueue, p);
        }
        else if (p->state == WAITING) {
            removeProcess(s->waitingQueue, p);
        }
        else if (p->state == RUNNING) {
            s->runningProcess = NULL;
        }

        moveToTerminated(s, p, s->currentTime);

        removeKillEvents(s, pid);
    }
}

void handleIO(Scheduler *s) {
    if (s == NULL) return;

    PCB *curr = s->waitingQueue->head;

    while (curr) {
        PCB *next = curr->next;

        curr->ioRemaining--;

        if (curr->ioRemaining <= 0) {
            removeProcess(s->waitingQueue, curr);

            curr->state = READY;
            enqueue(s->readyQueue, curr);
        }

        curr = next;
    }
}

void scheduleProcess(Scheduler *s) {
    if (s == NULL || s->runningProcess != NULL)
        return;

    PCB *p = dequeue(s->readyQueue);

    if (p != NULL) {
        p->state = RUNNING;
        s->runningProcess = p;
    }
}

void executeTick(Scheduler *s) {
    if (s == NULL) return;

    // Apply KILL events at the beginning of the tick
    handleKillEvents(s);

    // Select the next process
    scheduleProcess(s);

    // Increment waiting time for processes remaining in Ready Queue
    PCB *curr = s->readyQueue->head;

    while (curr) {
        curr->waitingTime++;
        curr = curr->next;
    }

    // Execute one CPU unit
    if (s->runningProcess != NULL) {
        PCB *p = s->runningProcess;

        p->remainingTime--;
        p->executedTime++;
    }

    // Progress I/O operations that were already waiting
    handleIO(s);

    // Handle the currently running process
    if (s->runningProcess != NULL) {
        PCB *p = s->runningProcess;

        if (p->remainingTime == 0) {
            s->runningProcess = NULL;
            moveToTerminated(s, p, s->currentTime + 1);
        }
        else if (!p->ioDone &&
                 p->ioDuration > 0 &&
                 p->executedTime == p->ioStart) {

            s->runningProcess = NULL;

            p->ioDone = 1;
            p->state = WAITING;

            enqueue(s->waitingQueue, p);
        }
    }

    // Advance system clock
    s->currentTime++;
}

void runScheduler(Scheduler *s) {
    if (s == NULL || s->processMap == NULL)
        return;

    while (s->terminatedQueue->size < s->processMap->size) {
        executeTick(s);

        // One-second delay between CPU ticks
        #ifdef _WIN32
            Sleep(1000);
        #else
            sleep(1);
        #endif
    }
}

void displayResults(Scheduler *s) {
    if (s == NULL || s->processMap == NULL)
        return;

    int hasKilled = 0;

    // Check whether any process was killed
    for (int i = 0; i < s->processMap->capacity; i++) {
        HashNode *node = *(s->processMap->table + i);

        while (node) {
            if (node->process->state == TERMINATED &&
                node->process->executedTime < node->process->burstTime) {
                hasKilled = 1;
                break;
            }

            node = node->next;
        }

        if (hasKilled) break;
    }

    printf("\n========== SCHEDULING RESULTS ==========\n\n");

    if (hasKilled) {
        printf("%-8s %-12s %-8s %-8s %-15s %-12s %-10s\n",
               "PID", "Name", "CPU", "IO", "Status",
               "Turnaround", "Waiting");
    } else {
        printf("%-8s %-12s %-8s %-8s %-12s %-10s\n",
               "PID", "Name", "CPU", "IO",
               "Turnaround", "Waiting");
    }

    // Display in original input order
    for (int order = 0; order < s->nextOrder; order++) {

        PCB *p = NULL;

        for (int i = 0; i < s->processMap->capacity; i++) {
            HashNode *node = *(s->processMap->table + i);

            while (node) {
                if (node->process->inputOrder == order) {
                    p = node->process;
                    break;
                }

                node = node->next;
            }

            if (p != NULL) break;
        }

        if (p == NULL || p->state != TERMINATED)
            continue;

        if (hasKilled) {
            if (p->executedTime < p->burstTime) {
                printf("%-8d %-12s %-8d %-8d KILLED at %-7d %-12s %-10s\n",
                       p->pid, p->name, p->burstTime, p->ioDuration,
                       p->completionTime, "-", "-");
            } else {
                printf("%-8d %-12s %-8d %-8d %-15s %-12d %-10d\n",
                       p->pid, p->name, p->burstTime, p->ioDuration,
                       "OK", p->completionTime,
                       p->completionTime - p->burstTime);
            }
        } else {
            printf("%-8d %-12s %-8d %-8d %-12d %-10d\n",
                   p->pid, p->name, p->burstTime, p->ioDuration,
                   p->completionTime,
                   p->completionTime - p->burstTime);
        }
    }

    printf("\n========================================\n");
}


int main() {
    int n, capacity;
    int validInput = 1;

    printf("Enter number of processes: ");

    if (scanf("%d", &n) != 1 || n <= 0) {
        printf("Invalid number of processes.\n");
        return 1;
    }

    capacity = n * 2 + 1;

    Scheduler *s = initializeScheduler(capacity);

    if (s == NULL) {
        printf("Scheduler initialization failed.\n");
        return 1;
    }

    // Add processes
    for (int i = 0; i < n && validInput; i++) {
        int pid, burstTime, ioStart, ioDuration;
        char name[50];

        printf("\nEnter details for process %d:\n", i + 1);

        printf("PID: ");
        if (scanf("%d", &pid) != 1) {
            validInput = 0;
            break;
        }

        printf("Name: ");
        if (scanf("%49s", name) != 1) {
            validInput = 0;
            break;
        }

        printf("CPU Burst Time: ");
        if (scanf("%d", &burstTime) != 1) {
            validInput = 0;
            break;
        }

        printf("I/O Start Time (0 if no I/O): ");
        if (scanf("%d", &ioStart) != 1) {
            validInput = 0;
            break;
        }

        printf("I/O Duration (0 if no I/O): ");
        if (scanf("%d", &ioDuration) != 1) {
            validInput = 0;
            break;
        }

        if (!addProcess(s, pid, name, burstTime, ioStart, ioDuration)) {
            printf("Failed to add process.\n");
            validInput = 0;
        }
    }

    // Add KILL events
    int k = 0;

    if (validInput) {
        printf("\nEnter number of KILL events: ");

        if (scanf("%d", &k) != 1 || k < 0) {
            validInput = 0;
        }
    }

    for (int i = 0; i < k && validInput; i++) {
        int pid, killTime;

        printf("\nEnter KILL event %d:\n", i + 1);

        printf("PID: ");
        if (scanf("%d", &pid) != 1) {
            validInput = 0;
            break;
        }

        printf("Kill Time: ");
        if (scanf("%d", &killTime) != 1) {
            validInput = 0;
            break;
        }

        if (!addKillEvent(s, pid, killTime)) {
            printf("Failed to add KILL event.\n");
            validInput = 0;
        }
    }

    if (validInput) {
        printf("\nStarting FCFS Scheduler...\n");

        runScheduler(s);
        displayResults(s);
    } else {
        printf("\nInvalid input. Scheduler execution cancelled.\n");
    }

    destroyScheduler(s);

    return validInput ? 0 : 1;
}