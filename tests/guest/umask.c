// SPDX-License-Identifier: GPL-3.0-or-later

// The first process starts with XNU's umask, 022, whatever ikernel was started with (the
// app's 077, adb shell's 0; scripts/test-guest.sh starts it with 077), and a child keeps the
// mask its parent set, through fork and through posix_spawn.
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

int main(int argc, char** argv) {
  if (argc == 2 && !strcmp(argv[1], "child")) return umask(0) == 027 ? 0 : 1;
  int bad = 0;
  mode_t first = umask(022);
  if (first != 022) {
    printf("the first process's umask is %03o, not 022\n", first);
    bad = 1;
  }
  char name[] = "/tmp/idroid_umask_XXXXXX";
  if (!mkdtemp(name) || rmdir(name)) {
    printf("no temporary name\n");
    return 1;
  }
  int fd = open(name, O_CREAT | O_EXCL | O_WRONLY, 0666);
  struct stat st;
  if (fd < 0) {
    printf("open: cannot make %s\n", name);
    bad = 1;
  } else {
    if (fstat(fd, &st)) {
      perror("fstat");
      bad = 1;
    } else if ((st.st_mode & 0777) != 0644) {
      printf("a file made with 0666 under umask 022 is %03o, not 644\n", st.st_mode & 0777);
      bad = 1;
    }
    close(fd);
    unlink(name);
  }
  umask(027);
  pid_t pid = fork();
  if (pid == 0) _exit(umask(0) == 027 ? 0 : 1);
  int status;
  if (pid < 0 || waitpid(pid, &status, 0) != pid || !WIFEXITED(status) || WEXITSTATUS(status)) {
    printf("a forked child does not keep its parent's umask 027\n");
    bad = 1;
  }
  char* args[] = {argv[0], "child", NULL};
  if (posix_spawn(&pid, argv[0], NULL, NULL, args, environ) ||
      waitpid(pid, &status, 0) != pid || !WIFEXITED(status) || WEXITSTATUS(status)) {
    printf("a spawned child does not keep its parent's umask 027\n");
    bad = 1;
  }
  if (!bad) puts("done");
  return bad;
}
