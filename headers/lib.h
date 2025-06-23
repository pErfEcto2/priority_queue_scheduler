#ifndef LIB_H
#define LIB_H

#include <pthread.h>

#define MAX_TASKS 10
#define TIME_QUANTUM 1
#define SHM_KEY 12345
#define SCHEDULER_DELAY_SEC 0.1
#define GENERATOR_DELAY_SEC 0.1
#define WORKER_DELAY_SEC 0.1

typedef struct {
  int pid;
  char name[50];
  int priority;
  int burst_time;
  int remaining_time;
} Task;

typedef struct {
  Task tasks[MAX_TASKS];
  int size;
} TaskQueue;

typedef struct {
  TaskQueue queue;
  pthread_mutex_t mutex;
  pthread_mutex_t counter_mutex;
  pthread_mutex_t tasks_since_last_sort_mutex;
  long long tasks_completed;
  int tasks_since_last_sort;
} SharedData;

void init_shared_data(SharedData *sd);
void worker_process(SharedData *sd, int worker_id);
void scheduler_process(SharedData *sd);
void task_generator_process(SharedData *sd);

#endif // LIB_H
