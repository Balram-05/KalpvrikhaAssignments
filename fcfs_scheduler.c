
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#define HASH_SIZE 101
#define NAME_SIZE 50

/* ==================== PROCESS STATES ==================== */

typedef enum {
    READY,
    RUNNING,
    WAITING,
    TERMINATED
} State;

/* ==================== PROCESS CONTROL BLOCK ==================== */

typedef struct PCB {
    int pid;
    char name[NAME_SIZE];

    int cpu_burst;
    int cpu_done;

    int io_start;
    int io_duration;
    int io_remaining;

    int completion_time;
    int killed;

    State state;

    struct PCB *hash_next;
} PCB;

/* ==================== QUEUE STRUCTURES ==================== */

typedef struct Node {
    PCB *process;
    struct Node *next;
} Node;

typedef struct {
    Node *front;
    Node *rear;
} Queue;

/* ==================== SCHEDULED EVENTS ==================== */

typedef enum {
    KILL_EVENT,
    SHOW_EVENT
} EventType;

typedef struct {
    int pid;
    int time;
    EventType type;
} Event;

/* ==================== GLOBAL VARIABLES ==================== */

PCB *hashmap[HASH_SIZE] = {NULL};

Queue readyQueue = {NULL, NULL};
Queue waitingQueue = {NULL, NULL};
Queue terminatedQueue = {NULL, NULL};

int activeProcesses = 0;

/* ==================== HASHMAP ==================== */

int hashFunction(int pid) {
    return pid % HASH_SIZE;
}

void insertProcess(PCB *p) {
    int index = hashFunction(p->pid);

    p->hash_next = hashmap[index];
    hashmap[index] = p;
}

PCB *getProcess(int pid) {
    int index = hashFunction(pid);

    PCB *current = hashmap[index];

    while (current != NULL) {
        if (current->pid == pid)
            return current;

        current = current->hash_next;
    }

    return NULL;
}

/* ==================== QUEUE OPERATIONS ==================== */

void enqueue(Queue *q, PCB *p) {
    Node *newNode = malloc(sizeof(Node));

    if (newNode == NULL) {
        printf("Memory allocation failed!\n");
        exit(EXIT_FAILURE);
    }

    newNode->process = p;
    newNode->next = NULL;

    if (q->rear == NULL) {
        q->front = q->rear = newNode;
    }
    else {
        q->rear->next = newNode;
        q->rear = newNode;
    }
}

PCB *dequeue(Queue *q) {
    if (q->front == NULL)
        return NULL;

    Node *temp = q->front;
    PCB *p = temp->process;

    q->front = q->front->next;

    if (q->front == NULL)
        q->rear = NULL;

    free(temp);

    return p;
}

void removeFromQueue(Queue *q, PCB *p) {
    Node *current = q->front;
    Node *previous = NULL;

    while (current != NULL) {
        if (current->process == p) {

            if (previous == NULL)
                q->front = current->next;
            else
                previous->next = current->next;

            if (q->rear == current)
                q->rear = previous;

            free(current);
            return;
        }

        previous = current;
        current = current->next;
    }
}

/* ==================== PROCESS INSPECTION ==================== */

void inspectProcess(int pid, int time) {
    PCB *p = getProcess(pid);

    if (p == NULL) {
        printf("[TIME %d] PID %d not found.\n", time, pid);
        return;
    }

    const char *stateNames[] = {
        "READY", "RUNNING", "WAITING", "TERMINATED"
    };

    printf("\n---------- PROCESS DETAILS ----------\n");

    printf("Time          : %d\n", time);
    printf("PID           : %d\n", p->pid);
    printf("Name          : %s\n", p->name);
    printf("CPU Burst     : %d\n", p->cpu_burst);
    printf("CPU Completed : %d\n", p->cpu_done);
    printf("I/O Duration  : %d\n", p->io_duration);
    printf("I/O Remaining : %d\n", p->io_remaining);
    printf("State         : %s\n", stateNames[p->state]);

    if (p->killed)
        printf("Status        : KILLED\n");

    printf("-------------------------------------\n");
}

/* ==================== PROCESS TERMINATION ==================== */

void terminateProcess(PCB *p, int time, int isKilled) {
    if (p->state == TERMINATED)
        return;

    p->state = TERMINATED;
    p->completion_time = time;
    p->killed = isKilled;

    enqueue(&terminatedQueue, p);

    activeProcesses--;
}

/* ==================== EVENT HANDLING ==================== */

void processEvents(
    Event events[],
    int eventCount,
    int *eventIndex,
    int time,
    PCB **running
) {
    while (*eventIndex < eventCount &&
           events[*eventIndex].time == time) {

        Event e = events[*eventIndex];

        PCB *p = getProcess(e.pid);

        if (e.type == KILL_EVENT) {

            if (p != NULL && p->state != TERMINATED) {

                printf("\n[TIME %d] KILL: PID %d (%s)\n",
                       time, p->pid, p->name);

                if (*running == p)
                    *running = NULL;

                removeFromQueue(&readyQueue, p);
                removeFromQueue(&waitingQueue, p);

                terminateProcess(p, time, 1);
            }
            else {
                printf("[TIME %d] KILL ignored for PID %d\n",
                       time, e.pid);
            }
        }

        else {
            inspectProcess(e.pid, time);
        }

        (*eventIndex)++;
    }
}

/* ==================== I/O MANAGEMENT ==================== */

void updateIO(int time) {
    Node *current = waitingQueue.front;

    while (current != NULL) {

        Node *next = current->next;
        PCB *p = current->process;

        p->io_remaining--;

        printf("[TIME %d] I/O progress: PID %d, remaining = %d\n",
               time, p->pid, p->io_remaining);

        if (p->io_remaining == 0) {

            printf("[TIME %d] I/O completed: PID %d (%s)\n",
                   time + 1, p->pid, p->name);

            removeFromQueue(&waitingQueue, p);

            p->state = READY;

            enqueue(&readyQueue, p);
        }

        current = next;
    }
}

/* ==================== FCFS SCHEDULER ==================== */

void simulate(Event events[], int eventCount) {
    int time = 0;
    int eventIndex = 0;

    PCB *running = NULL;

    printf("\n========== SIMULATION STARTED ==========\n");

    while (activeProcesses > 0) {

        printf("\n========== TIME %d ==========\n", time);

        /* 1. Handle scheduled events */

        processEvents(
            events,
            eventCount,
            &eventIndex,
            time,
            &running
        );

        /* 2. Select next process using FCFS */

        if (running == NULL) {

            running = dequeue(&readyQueue);

            if (running != NULL) {

                running->state = RUNNING;

                printf("[TIME %d] CPU assigned to PID %d (%s)\n",
                       time, running->pid, running->name);
            }
        }

        /* 3. Execute one CPU time unit */

        if (running != NULL) {

            running->cpu_done++;

            printf("[TIME %d] Executing PID %d (%s): %d/%d\n",
                   time,
                   running->pid,
                   running->name,
                   running->cpu_done,
                   running->cpu_burst);
        }
        else {
            printf("[TIME %d] CPU IDLE\n", time);
        }

        /* 4. Update all existing I/O operations */

        updateIO(time);

        /* 5. Check running process */

        if (running != NULL) {

            PCB *p = running;

            /* Check I/O request */

            if (p->io_start > 0 &&
                p->cpu_done == p->io_start) {

                printf("[TIME %d] PID %d blocked for I/O\n",
                       time + 1, p->pid);

                p->io_remaining = p->io_duration;
                p->io_start = 0;

                p->state = WAITING;

                enqueue(&waitingQueue, p);

                running = NULL;
            }

            /* Check CPU completion */

            else if (p->cpu_done == p->cpu_burst) {

                printf("[TIME %d] PID %d (%s) completed\n",
                       time + 1, p->pid, p->name);

                running = NULL;

                terminateProcess(p, time + 1, 0);
            }
        }

        /* 6. Advance clock */

        time++;

        if (activeProcesses > 0)
            Sleep(1000);
    }

    printf("\n========== SIMULATION FINISHED ==========\n");
}

/* ==================== EVENT SORTING ==================== */

int compareEvents(const void *a, const void *b) {
    const Event *e1 = a;
    const Event *e2 = b;

    if (e1->time != e2->time)
        return e1->time - e2->time;

    /* KILL events execute before SHOW events */

    return e1->type - e2->type;
}

/* ==================== FINAL RESULTS ==================== */

void displayResults() {
    printf("\n\n=============== FINAL RESULTS ===============\n\n");

    printf("%-8s %-12s %-8s %-6s %-12s %-10s %-15s\n",
           "PID", "Name", "CPU", "IO",
           "Turnaround", "Waiting", "Status");

    printf("--------------------------------------------------------------------------\n");

    PCB *p;

    while ((p = dequeue(&terminatedQueue)) != NULL) {

        if (p->killed) {

            printf("%-8d %-12s %-8d %-6d %-12s %-10s KILLED at %d\n",
                   p->pid, p->name,
                   p->cpu_burst, p->io_duration,
                   "-", "-", p->completion_time);
        }
        else {

            int turnaround = p->completion_time;
            int waiting = turnaround - p->cpu_burst;

            printf("%-8d %-12s %-8d %-6d %-12d %-10d OK\n",
                   p->pid, p->name,
                   p->cpu_burst, p->io_duration,
                   turnaround, waiting);
        }
    }

    printf("--------------------------------------------------------------------------\n");
}

/* ==================== MEMORY CLEANUP ==================== */

void freeAllMemory() {

    Queue *queues[] = {
        &readyQueue,
        &waitingQueue,
        &terminatedQueue
    };

    for (int i = 0; i < 3; i++) {
        while (dequeue(queues[i]) != NULL) {
            /* Queue nodes are freed by dequeue */
        }
    }

    for (int i = 0; i < HASH_SIZE; i++) {

        PCB *current = hashmap[i];

        while (current != NULL) {

            PCB *temp = current;
            current = current->hash_next;

            free(temp);
        }

        hashmap[i] = NULL;
    }
}

/* ==================== MAIN FUNCTION ==================== */

int main() {

    int status = 0;
    int eventCount = 0;
    int eventCapacity = 10;

    Event *events = malloc(eventCapacity * sizeof(Event));

    if (events == NULL) {
        printf("Memory allocation failed!\n");
        status = 1;
        goto cleanup;
    }

    printf("============================================\n");
    printf("       FCFS PROCESS SCHEDULER SIMULATOR\n");
    printf("============================================\n");

    printf("\nProcess format:\n");
    printf("NAME PID CPU_BURST IO_START IO_DURATION\n");

    printf("\nFor no I/O, enter: - - or 0 0\n");

    printf("\nKill event format:\n");
    printf("KILL PID TIME\n");

    printf("\nInspection event format:\n");
    printf("SHOW PID TIME\n");

    printf("\nPress Ctrl+Z and Enter (Windows) to start.\n\n");

    char input[NAME_SIZE];

    while (scanf("%49s", input) == 1) {

        /* Read scheduled events */

        if (strcmp(input, "KILL") == 0 ||
            strcmp(input, "SHOW") == 0) {

            int pid, eventTime;

            if (scanf("%d %d", &pid, &eventTime) != 2 ||
                pid <= 0 || eventTime < 0) {

                printf("Invalid event input.\n");
                status = 1;
                goto cleanup;
            }

            if (eventCount == eventCapacity) {

                eventCapacity *= 2;

                Event *temp = realloc(
                    events,
                    eventCapacity * sizeof(Event)
                );

                if (temp == NULL) {
                    printf("Memory allocation failed!\n");
                    status = 1;
                    goto cleanup;
                }

                events = temp;
            }

            events[eventCount].pid = pid;
            events[eventCount].time = eventTime;

            events[eventCount].type =
                (strcmp(input, "KILL") == 0)
                ? KILL_EVENT : SHOW_EVENT;

            eventCount++;
        }

        /* Read process details */

        else {

            PCB *p = calloc(1, sizeof(PCB));

            if (p == NULL) {
                printf("Memory allocation failed!\n");
                status = 1;
                goto cleanup;
            }

            strcpy(p->name, input);

            char ioStart[20], ioDuration[20];

            if (scanf("%d %d %19s %19s",
                      &p->pid,
                      &p->cpu_burst,
                      ioStart,
                      ioDuration) != 4) {

                free(p);
                printf("Invalid process input.\n");
                status = 1;
                goto cleanup;
            }

            if (p->pid <= 0 ||
                p->cpu_burst <= 0 ||
                getProcess(p->pid) != NULL) {

                free(p);
                printf("Invalid or duplicate PID/CPU burst.\n");
                status = 1;
                goto cleanup;
            }

            /* Read I/O information */

            int start = atoi(ioStart);
            int duration = atoi(ioDuration);

            if ((strcmp(ioStart, "-") == 0 || start == 0) &&
                (strcmp(ioDuration, "-") == 0 || duration == 0)) {

                p->io_start = 0;
                p->io_duration = 0;
            }
            else if (start > 0 &&
                     start < p->cpu_burst &&
                     duration > 0) {

                p->io_start = start;
                p->io_duration = duration;
            }
            else {

                printf("Invalid I/O information for PID %d.\n", p->pid);
                free(p);

                status = 1;
                goto cleanup;
            }

            p->state = READY;

            /* Insert into HashMap and Ready Queue */

            insertProcess(p);
            enqueue(&readyQueue, p);

            activeProcesses++;

            printf("Process created: PID %d (%s)\n",
                   p->pid, p->name);
        }
    }

    /* Sort scheduled events */

    qsort(events, eventCount, sizeof(Event), compareEvents);

    if (activeProcesses == 0) {
        printf("\nNo processes were entered.\n");
        goto cleanup;
    }

    /* Start scheduler */

    simulate(events, eventCount);

    /* Display final statistics */

    displayResults();

    printf("\nAll processes handled successfully.\n");

cleanup:

    free(events);
    freeAllMemory();

    return status;
}
