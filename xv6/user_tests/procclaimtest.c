#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(void)
{
  int first, second, third, later;
  int status;

  printf("procclaimtest: set active-child limit to 2\n");
  if(setprocclaim(2) < 0){
    printf("procclaimtest: setprocclaim failed\n");
    exit(1);
  }

  first = fork();
  if(first < 0){ printf("procclaimtest: first fork failed\n"); exit(1); }
  if(first == 0){ pause(100); exit(11); }

  second = fork();
  if(second < 0){ printf("procclaimtest: second fork failed\n"); exit(1); }
  if(second == 0){ pause(150); exit(12); }

  third = fork();
  if(third >= 0){
    if(third == 0) exit(13);
    printf("procclaimtest: ERROR third child unexpectedly created\n");
    wait(0);
    wait(0);
    exit(1);
  }
  printf("procclaimtest: third fork correctly rejected\n");

  first = wait(&status);
  if(first < 0){ printf("procclaimtest: wait failed\n"); exit(1); }
  printf("procclaimtest: reaped child %d; slot released\n", first);

  later = fork();
  if(later < 0){ printf("procclaimtest: later fork should succeed\n"); exit(1); }
  if(later == 0) exit(0);

  wait(0);
  wait(0);
  if(setprocclaim(0) < 0){ printf("procclaimtest: disable failed\n"); exit(1); }
  printf("procclaimtest: PASS\n");
  exit(0);
}
