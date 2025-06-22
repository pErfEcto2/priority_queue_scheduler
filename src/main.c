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

void cleanup(int sig) {
  for (int i = 0; i < num_children; i++) {
    if (child_pids[i] > 0) {
      kill(child_pids[i], SIGTERM);
    }
  }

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
  signal(SIGINT, cleanup);

  int num_workers;
  num_workers = (argc == 2) ? atoi(argv[1]) : 1;
  num_workers = (num_workers < 1) ? 1 : num_workers;

  child_pids = malloc((num_workers + 1) * sizeof(pid_t));

  int shmid = shmget(SHM_KEY, sizeof(SharedData), IPC_CREAT | 0666);
  if (shmid == -1) {
    perror("shmget failed");
    return 1;
  }

  SharedData *shared_data = (SharedData *)shmat(shmid, NULL, 0);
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
      perror("fork failed");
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
    perror("fork failed");
    cleanup(0);
    return 1;
  }
  child_pids[num_workers] = scheduler_pid;
  num_children = num_workers + 1;

  // Run for 30 seconds
  sleep(30);

  cleanup(0);

  printf("System shutdown complete.\n");
  return 0;
}
