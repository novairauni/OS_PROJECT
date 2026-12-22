#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

// Member 3: recoverproc(pid) test for xv6-riscv (pinned commit fa2ddcb).
// 1. Invalid targets are rejected, and init (pid 1) is protected.
// 2. A victim blocked inside the kernel on a pipe read (a wait that never ends by itself,
//    as in a deadlock) is recovered promptly and reaped with status -1.
// 3. A victim sleeping in pause() is recovered promptly, not after its sleep runs out.
// 4. A pid that has already been reaped is rejected.

static int
fail(char *msg, int value)
{
  printf("recovertest: FAIL %s (%d)\n", msg, value);
  exit(1);
}

static void
recover_and_reap(int pid, char *what)
{
  int status = 0;
  int t0 = uptime();
  if(recoverproc(pid) < 0)
    fail("recoverproc refused a live victim", pid);
  if(wait(&status) != pid)
    fail("wait did not reap the victim", pid);
  int ticks = uptime() - t0;
  if(status != -1)
    fail("victim exit status is not -1", status);
  if(ticks > 20)
    fail("recovery took too long (ticks)", ticks);
  printf("recovertest: %s victim %d recovered in %d tick(s), status %d\n", what, pid, ticks, status);
}

int
main(void)
{
  if(recoverproc(0) >= 0) fail("pid 0 accepted", 0);
  if(recoverproc(-5) >= 0) fail("negative pid accepted", -5);
  if(recoverproc(1) >= 0) fail("init (pid 1) accepted", 1);
  if(recoverproc(30000) >= 0) fail("unknown pid accepted", 30000);

  // Victim blocked on a pipe whose write end stays open in the parent: read() never returns by itself.
  int fds[2];
  if(pipe(fds) < 0) fail("pipe failed", -1);
  int blocked = fork();
  if(blocked < 0) fail("fork failed", blocked);
  if(blocked == 0){
    char c;
    close(fds[1]);
    read(fds[0], &c, 1);
    exit(7);  // reached only if read() returned, which must not happen
  }
  pause(2);
  recover_and_reap(blocked, "pipe-blocked");
  close(fds[0]);
  close(fds[1]);

  // Victim sleeping for 1000 ticks.
  int sleeper = fork();
  if(sleeper < 0) fail("fork failed", sleeper);
  if(sleeper == 0){
    pause(1000);
    exit(7);
  }
  pause(2);
  recover_and_reap(sleeper, "sleeping");

  if(recoverproc(sleeper) >= 0) fail("already reaped pid accepted", sleeper);

  printf("recovertest: PASS\n");
  exit(0);
}
