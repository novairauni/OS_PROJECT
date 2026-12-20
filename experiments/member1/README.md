# Member 1 performance evidence

Run Performance Center → **Run six workloads**. The app measures both the single-instance DFS model and the multiple-instance matrix model at these required synthetic sizes:

`(5 processes, 3 resources), (10,5), (25,10), (50,20), (100,30), (200,50)`.

The UI records the actual execution time, visited nodes, processed edges and estimated memory for the algorithm selected by the workload. Record Ubuntu/GCC/Qt versions and machine/VM CPU/RAM details in the final report. Do not copy sample/fabricated numbers into the report.

## Example scenario files

- `multi_instance_deadlock.json`: a **multiple-instance deadlock**. P1–P4 each hold one instance and wait for the other pool; both pools are full. Matrix detection reports P1–P4 deadlocked and P5 not deadlocked. Open it with Graph Editor → **Load**.
- The built-in **Multiple instances** scenario shows the opposite case: a cycle in the graph **without** a deadlock.
