#include <ctype.h>
#include <dirent.h>
#include <getopt.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>
typedef struct {
  pid_t pid;
  pid_t ppid;
  char comm[256];
  pid_t *children;
  size_t num_children;
  bool visited;
  bool valid;
} Node;

Node processes[655350] = {0};

static int read_comm(pid_t pid, char *buf, size_t n) {
  char path[64];
  snprintf(path, sizeof(path), "/proc/%d/comm", pid);
  FILE *f = fopen(path, "r");
  if (!f)
    return -1;
  if (!fgets(buf, (int)n, f)) {
    fclose(f);
    return -1;
  }
  buf[strcspn(buf, "\n")] = 0;
  fclose(f);
  return 0;
}

static int get_ppid_from_stat(pid_t pid, pid_t *ppid_out) {
  char path[64], line[4096];
  snprintf(path, sizeof(path), "/proc/%d/stat", pid);
  FILE *f = fopen(path, "r");
  if (!f)
    return -1;
  if (!fgets(line, sizeof(line), f)) {
    fclose(f);
    return -1;
  }
  fclose(f);

  int id, ppid;
  char comm[256], state;
  if (sscanf(line, "%d (%255[^)]) %c %d", &id, comm, &state, &ppid) != 4)
    return -1;
  *ppid_out = (pid_t)ppid;
  return 0;
}

void print_tree(pid_t pid, int depth) {
  if (pid <= 0 || pid >= 655350 || !processes[pid].valid)
    return;

  for (int i = 0; i < depth; i++)
    printf("  ");
  printf("%s(%d)\n", processes[pid].comm, pid);

  for (size_t i = 0; i < processes[pid].num_children; i++) {
    print_tree(processes[pid].children[i], depth + 1);
  }
}


int main(int argc, char **argv) {
  // pid_t self = getpid();
  // pid_t parent = getppid();

  // char self_comm[256] = "?", parent_comm[256] = "?";
  // read_comm(self, self_comm, sizeof self_comm);
  // read_comm(parent, parent_comm, sizeof parent_comm);

  // printf("%s(%d)\n", parent_comm, parent);

  DIR *d = opendir("/proc");
  if (!d) {
    perror("opendir /proc");
    return 1;
  }

  struct dirent *de;
  while ((de = readdir(d)) != NULL) {
    if (!isdigit((unsigned char)de->d_name[0]))
      continue;
    pid_t pid = (pid_t)atoi(de->d_name);

    pid_t ppid;
    if (get_ppid_from_stat(pid, &ppid) != 0)
      continue;
    processes[pid].pid = pid;
    processes[pid].ppid = ppid;
    processes[pid].valid = true;
    processes[pid].children = NULL;
    processes[pid].num_children = 0;
    processes[pid].visited = false;
    read_comm(pid, processes[pid].comm, sizeof processes[pid].comm);

    if (processes[ppid].valid) {
      pid_t *new_children =
          realloc(processes[ppid].children,
                  (processes[ppid].num_children + 1) * sizeof(pid_t));
      if (!new_children) {
        perror("realloc");
        closedir(d);
        return 1;
      }
      processes[ppid].children = new_children;
      processes[ppid].children[processes[ppid].num_children++] = pid;
    } else {
      if (ppid > 0 && ppid < 32768) {
        processes[ppid].valid = true;
        processes[ppid].pid = ppid;
        processes[ppid].ppid = 0;
        processes[ppid].children = malloc(sizeof(pid_t));
        if (!processes[ppid].children) {
          perror("malloc");
          closedir(d);
          return 1;
        }
        processes[ppid].children[0] = pid;
        processes[ppid].num_children = 1;
      }
    }

    // printf("  |- %s(%d)%s\n", comm, pid, (pid == self) ? "  <== me" : "");
  }

  print_tree(1, 0);

  closedir(d);
  return 0;
}
