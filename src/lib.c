#include "../headers/lib.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

void init_shared_data(SharedData *sd) {
  sd->queue.size = 0;
  sd->tasks_completed = 0;
  sd->tasks_since_last_sort = 0;

  pthread_mutexattr_t attr;
  pthread_mutexattr_init(&attr);
  pthread_mutexattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
  pthread_mutex_init(&sd->mutex, &attr);
  pthread_mutex_init(&sd->counter_mutex, &attr);
  pthread_mutex_init(&sd->tasks_since_last_sort_mutex, &attr);
}

void quick_sort(Task *tasks, int left, int right) {
  if (left >= right)
    return;

  int pivot = tasks[(left + right) / 2].priority;
  int i = left, j = right;

  while (i <= j) {
    while (tasks[i].priority > pivot)
      i++;
    while (tasks[j].priority < pivot)
      j--;
    if (i <= j) {
      Task temp = tasks[i];
      tasks[i] = tasks[j];
      tasks[j] = temp;
      i++;
      j--;
    }
  }

  quick_sort(tasks, left, j);
  quick_sort(tasks, i, right);
}

void sort_queue(TaskQueue *q) { quick_sort(q->tasks, 0, q->size - 1); }

int enqueue(SharedData *sd, Task task) {
  pthread_mutex_lock(&sd->mutex);

  if (sd->queue.size >= MAX_TASKS) {
    pthread_mutex_unlock(&sd->mutex);
    return -1;
  }

  sd->queue.tasks[sd->queue.size++] = task;
  pthread_mutex_lock(&sd->tasks_since_last_sort_mutex);
  sd->tasks_since_last_sort++;
  pthread_mutex_unlock(&sd->tasks_since_last_sort_mutex);

  pthread_mutex_unlock(&sd->mutex);
  return 0;
}

Task dequeue(SharedData *sd) {
  pthread_mutex_lock(&sd->mutex);

  if (sd->queue.size <= 0) {
    pthread_mutex_unlock(&sd->mutex);
    Task empty_task = {0};
    return empty_task;
  }

  Task task = sd->queue.tasks[0];
  for (int i = 0; i < sd->queue.size - 1; i++) {
    sd->queue.tasks[i] = sd->queue.tasks[i + 1];
  }
  sd->queue.size--;

  pthread_mutex_unlock(&sd->mutex);
  return task;
}

void print_queue(SharedData *sd, const char *queue_name) {
  pthread_mutex_lock(&sd->mutex);

  printf("%s Queue [%d tasks]: ", queue_name, sd->queue.size);
  if (sd->queue.size == 0) {
    printf("Empty\n");
    pthread_mutex_unlock(&sd->mutex);
    return;
  }

  for (int i = 0; i < sd->queue.size; i++) {
    printf("%s(P%d, %d) ", sd->queue.tasks[i].name, sd->queue.tasks[i].priority,
           sd->queue.tasks[i].remaining_time);
  }
  printf("\n");

  pthread_mutex_unlock(&sd->mutex);
}

void task_generator_process(SharedData *sd) {
  int task_id = 1;

  while (1) {
    if (rand() % 2 == 0 || sd->queue.size >= MAX_TASKS) {
      usleep(GENERATOR_DELAY_SEC * 1000000);
      continue;
    }

    Task new_task;
    new_task.pid = task_id++;
    snprintf(new_task.name, sizeof(new_task.name), "Task%d", new_task.pid);
    new_task.priority = rand() % 5 + 1;
    new_task.burst_time = rand() % 6 + 1;
    new_task.remaining_time = new_task.burst_time;

    if (enqueue(sd, new_task) == 0) {
      printf("Generator: Added %s (Priority: %d, Burst: %d)\n", new_task.name,
             new_task.priority, new_task.burst_time);
    }

    usleep(GENERATOR_DELAY_SEC * 1000000);
  }
}

void worker_process(SharedData *sd, int worker_id) {
  while (1) {
    Task current_task = dequeue(sd);

    if (current_task.pid == 0) {
      usleep(WORKER_DELAY_SEC * 1000000);
      continue;
    }

    printf("Worker %d: Executing %s (Priority: %d, Remaining time: %d)\n",
           worker_id, current_task.name, current_task.priority,
           current_task.remaining_time);

    sleep((current_task.remaining_time > TIME_QUANTUM)
              ? TIME_QUANTUM
              : current_task.remaining_time);
    current_task.remaining_time -= TIME_QUANTUM;

    if (current_task.remaining_time > 0) {
      enqueue(sd, current_task);
    } else {
      pthread_mutex_lock(&sd->counter_mutex);
      sd->tasks_completed++;
      pthread_mutex_unlock(&sd->counter_mutex);
    }

    usleep(WORKER_DELAY_SEC * 1000000);
  }
}

void scheduler_process(SharedData *sd) {
  while (1) {
    if (sd->tasks_since_last_sort > (int)(MAX_TASKS * 0.25)) {
      sort_queue(&sd->queue);
      pthread_mutex_lock(&sd->tasks_since_last_sort_mutex);
      sd->tasks_since_last_sort = 0;
      pthread_mutex_unlock(&sd->tasks_since_last_sort_mutex);
    }

    print_queue(sd, "Main");
    usleep(SCHEDULER_DELAY_SEC * 1000000);
  }
}
