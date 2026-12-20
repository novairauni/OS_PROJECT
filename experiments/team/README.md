# Group performance experiment: incident workers

Question: how do cancellation time and cleanup time grow with the number of workers in one incident?

- Sizes: 1, 2, 4, 8, 16, 32 and 64 workers in one process group, averaged over 5 runs each.
- Cancellation time: from `killpg(SIGTERM)` until every worker has ended.
- Cleanup time: from that moment until `waitpid()` has reaped every worker and the group is confirmed empty.

How to run:
- **GUI:** Incident Simulator, **Workers vs time** tab, **Run experiment**. The CSV is saved to `~/deadlock_studio_results/`.
- **Command line:** `build/worker_group_tests build/incident_worker experiments/team/worker_group.csv`. It also checks pause, resume, cancel, reaping and lost workers, and it is a ctest.

No results are stored here yet. Run it on the team's Ubuntu machine and add the CSV.
