# Incident Replay & Smart Recovery Simulator (group feature)

Runs one whole incident step by step across the three modules and keeps a timeline that can be replayed and exported.

Buttons: Create Incident, Start Simulation, Pause, Resume, Step Forward, Stop Simulation, Replay Incident, Export Report.

## What one simulation does
1. Replays the graph's edges one by one (Member 1).
2. Detects deadlock with DFS or matrix detection (Member 1).
3. Checks safety and decides each pending request on a copy (Member 2).
4. Selects a victim with the chosen strategy, terminates it in the simulation and checks again, until the deadlock is resolved (Member 3).
5. Cancels the worker group and reaps it.

The simulation uses the modules' own algorithms on an isolated copy of the graph. It does not change the live Graph, Banker or Recovery pages.

## Processes
Each simulated process has one `incident_worker` child. All workers of an incident share one process group (`setpgid`, checked with `getpgid`).
- Pause and Resume send `SIGSTOP` and `SIGCONT` with `killpg`.
- Cancel sends `SIGTERM` to the group, uses `SIGKILL` only if a worker does not end within 2 seconds, reaps everything with `waitpid`, and confirms that the group is empty.
- The recovery victim's worker is ended on its own. Only children of this application are ever signalled.
- Workers also end when the application closes their control pipe, so none is left behind if it crashes.

## Files
- `src/incident_simulation.cpp`: the step machine, pure C++.
- `src/incident_process_group.cpp`: the process group, POSIX only.
- `src/worker_group_experiment.cpp`: workers against cancellation and cleanup time.
- `processes/incident_worker.cpp`: the worker.
- `gui/incident_simulator_panel.cpp`: the page.
- `tests/`: `incident_simulation_tests` and `worker_group_tests`.
