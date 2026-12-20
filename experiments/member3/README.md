# Member 3 performance experiment: victim selection

Question: how does the time to select a victim grow with the number of deadlocked processes, for both strategies?

- Sizes: 2, 5, 10, 25, 50, 100 and 200 deadlocked processes. Each incident is one circular wait over the same number of single-instance resources, with seeded priorities and costs, so every run measures the same states.
- Strategies: A is Minimum Recovery Cost, B is Maximum Resource Release per Cost. Each is timed separately, averaged over 20 selections. The order alternates so that neither benefits from warm caches.
- Both strategies use the same validation and scoring step and differ only in how they pick the winner. Their curves are therefore expected to be close.

How to run:
- **GUI:** Recovery Manager, **Selection time** tab, **Run experiment**. The CSV is saved to `~/deadlock_studio_results/`.
- **Command line:** `build/recovery_benchmark experiments/member3/victim_selection.csv`. It is also a ctest.

No results are stored here yet. Run it on the team's Ubuntu machine and add the CSV.
