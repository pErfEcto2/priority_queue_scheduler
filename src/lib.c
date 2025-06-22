#include "../headers/lib.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

void init_shared_data(SharedData *sd) {
  sd->queue.front = 0;
  sd->queue.rear = -1;
  sd->queue.size = 0;

  pthread_mutexattr_t attr;
  pthread_mutexattr_init(&attr);
  pthread_mutexattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
  pthread_mutex_init(&sd->mutex, &attr);
}

int enqueue(SharedData *sd, Task task) {
  pthread_mutex_lock(&sd->mutex);

  if (sd->queue.size >= MAX_TASKS) {
    pthread_mutex_unlock(&sd->mutex);
    return -1;
  }

  sd->queue.rear = (sd->queue.rear + 1) % MAX_TASKS;
  sd->queue.tasks[sd->queue.rear] = task;
  sd->queue.size++;

  pthread_mutex_unlock(&sd->mutex);
  return 0;
}

Task dequeue_highest_priority(SharedData *sd) {
  pthread_mutex_lock(&sd->mutex);

  if (sd->queue.size <= 0) {
    pthread_mutex_unlock(&sd->mutex);
    Task empty_task = {0};
    return empty_task;
  }

  int highest_priority = 0;
  int highest_priority_index = sd->queue.front;

  int index = sd->queue.front;
  for (int i = 0; i < sd->queue.size; i++) {
    if (sd->queue.tasks[index].priority > highest_priority) {
      highest_priority = sd->queue.tasks[index].priority;
      highest_priority_index = index;
    }
    index = (index + 1) % MAX_TASKS;
  }

  Task highest_priority_task = sd->queue.tasks[highest_priority_index];

  // Shift remaining tasks
  for (int i = highest_priority_index; i != sd->queue.rear;
       i = (i + 1) % MAX_TASKS) {
    sd->queue.tasks[i] = sd->queue.tasks[(i + 1) % MAX_TASKS];
  }

  sd->queue.rear = (sd->queue.rear - 1 + MAX_TASKS) % MAX_TASKS;
  sd->queue.size--;

  pthread_mutex_unlock(&sd->mutex);
  return highest_priority_task;
}

void print_queue(SharedData *sd, const char *queue_name) {
  pthread_mutex_lock(&sd->mutex);

  printf("%s Queue [%d tasks]: ", queue_name, sd->queue.size);
  if (sd->queue.size == 0) {
    printf("Empty\n");
    pthread_mutex_unlock(&sd->mutex);
    return;
  }

  int index = sd->queue.front;
  for (int i = 0; i < sd->queue.size; i++) {
    printf("%s(P%d, %d) ", sd->queue.tasks[index].name,
           sd->queue.tasks[index].priority,
           sd->queue.tasks[index].remaining_time);
    index = (index + 1) % MAX_TASKS;
  }
  printf("\n");

  pthread_mutex_unlock(&sd->mutex);
}

void worker_process(SharedData *sd, int worker_id) {
  while (1) {
    Task current_task = dequeue_highest_priority(sd);

    if (current_task.pid == 0) {
      printf("Worker %d: No tasks, waiting...\n", worker_id);
      usleep(WORKER_DELAY_SEC * 1000000);
      continue;
    }

    printf("Worker %d: Executing %s (Priority: %d) for %d seconds\n", worker_id,
           current_task.name, current_task.priority,
           (current_task.remaining_time > TIME_QUANTUM)
               ? TIME_QUANTUM
               : current_task.remaining_time);

    sleep((current_task.remaining_time > TIME_QUANTUM)
              ? TIME_QUANTUM
              : current_task.remaining_time);
    current_task.remaining_time -= TIME_QUANTUM;

    if (current_task.remaining_time > 0) {
      printf("Worker %d: Task %s not completed, requeuing\n", worker_id,
             current_task.name);
      enqueue(sd, current_task);
    } else {
      printf("Worker %d: Task %s completed\n", worker_id, current_task.name);
    }

    usleep(WORKER_DELAY_SEC * 1000000 - 2000 + rand() % 1001);
  }
}

void scheduler_process(SharedData *sd) {
  srand(time(NULL));
  int task_id = 1;

  while (1) {
    if (rand() % 2 == 0 || sd->queue.size >= MAX_TASKS)
      goto print_and_sleep;

    Task new_task;
    new_task.pid = task_id++;
    snprintf(new_task.name, sizeof(new_task.name), "Task%d", new_task.pid);
    new_task.priority = rand() % 5 + 1;
    new_task.burst_time = rand() % 6 + 1;
    new_task.remaining_time = new_task.burst_time;

    if (enqueue(sd, new_task) == 0) {
      printf("Scheduler: Added %s (Priority: %d, Burst: %d)\n", new_task.name,
             new_task.priority, new_task.burst_time);
    }

  print_and_sleep:
    print_queue(sd, "Main");
    usleep(SCHEDULER_DELAY_SEC * 1000000);
  }
}
