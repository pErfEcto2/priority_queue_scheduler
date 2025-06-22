#ifndef LIB_H
#define LIB_H

#include <pthread.h>

#define MAX_TASKS 10
#define TIME_QUANTUM 1
#define SHM_KEY 12345
#define SCHEDULER_DELAY_SEC 0.5
#define WORKER_DELAY_SEC 0.5

typedef struct {
  int pid;
  char name[50];
  int priority;
  int burst_time;
  int remaining_time;
} Task;

typedef struct {
  Task tasks[MAX_TASKS];
  int front, rear; // circle buffer with MAX_TASKS elements
  int size;
} TaskQueue;

typedef struct {
  TaskQueue queue;
  pthread_mutex_t mutex;
} SharedData;

void init_shared_data(SharedData *sd);
int enqueue(SharedData *sd, Task task);
Task dequeue_highest_priority(SharedData *sd);
void print_queue(SharedData *sd, const char *queue_name);
void worker_process(SharedData *sd, int worker_id);
void scheduler_process(SharedData *sd);

#endif // LIB_H
