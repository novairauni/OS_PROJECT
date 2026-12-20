#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(void)
{
  int observed;
  volatile int i;

  if (dlwatch(1) < 0) {
    printf("dlwatchtest: enable failed\n");
    exit(1);
  }

  // A CPU workload long enough for timer-driven scheduling/yields to occur.
  for (i = 0; i < 10000000; i++) {
    if ((i % 1000000) == 0)
      sleep(1);
  }

  observed = dlwatch(0);
  if (observed < 0) {
    printf("dlwatchtest: disable/read failed\n");
    exit(1);
  }

  printf("dlwatchtest: observed %d scheduling dispatch events\n", observed);
  if (observed == 0) {
    printf("dlwatchtest: expected at least one dispatch event\n");
    exit(1);
  }
  exit(0);
}
