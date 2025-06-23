#include "../headers/lib.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/shm.h>
#include <sys/wait.h>
#include <unistd.h>

pid_t *child_pids = NULL;
int num_children = 0;
SharedData *shared_data = NULL;
int shmid = -1;

void cleanup(int _) {
  for (int i = 0; i < num_children; i++) {
    if (child_pids[i] > 0) {
      kill(child_pids[i], SIGTERM);
    }
  }

  printf("\nComleted %lld tasks\n", shared_data->tasks_completed);

  if (shared_data != NULL) {
    shmdt(shared_data);
  }
  if (shmid != -1) {
    shmctl(shmid, IPC_RMID, NULL);
  }

  if (child_pids != NULL) {
    free(child_pids);
  }

  exit(0);
}

int main(int argc, char *argv[]) {
  srand(time(NULL));

  int num_workers = (argc == 2) ? atoi(argv[1]) : 1;
  num_workers = (num_workers < 1) ? 1 : num_workers;
  child_pids = malloc((num_workers + 2) * sizeof(pid_t));

  shmid = shmget(SHM_KEY, sizeof(SharedData), IPC_CREAT | 0666);
  if (shmid == -1) {
    perror("shmget failed");
    return 1;
  }

  shared_data = (SharedData *)shmat(shmid, NULL, 0);
  if (shared_data == (void *)-1) {
    perror("shmat failed");
    return 1;
  }

  init_shared_data(shared_data);

  for (int i = 0; i < num_workers; i++) {
    pid_t pid = fork();
    if (pid == 0) {
      worker_process(shared_data, i + 1);
      exit(0);
    } else if (pid == -1) {
      perror("worker fork failed");
      cleanup(0);
      return 1;
    }
    child_pids[i] = pid;
  }

  pid_t scheduler_pid = fork();
  if (scheduler_pid == 0) {
    scheduler_process(shared_data);
    exit(0);
  } else if (scheduler_pid == -1) {
    perror("scheduler fork failed");
    cleanup(0);
    return 1;
  }

  pid_t generator_pid = fork();
  if (generator_pid == 0) {
    task_generator_process(shared_data);
    exit(0);
  } else if (generator_pid == -1) {
    perror("generator fork failed");
    cleanup(0);
    return 1;
  }

  signal(SIGINT, cleanup);

  child_pids[num_workers] = scheduler_pid;
  child_pids[num_workers + 1] = generator_pid;
  num_children = num_workers + 2;

  sleep(30);

  cleanup(0);

  return 0;
}
