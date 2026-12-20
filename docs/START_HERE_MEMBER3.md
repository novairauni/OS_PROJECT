# Start here — Member 3 Recovery Manager walkthrough

## 1. Build and launch

Run inside the Ubuntu VMware environment, not Windows PowerShell:

```bash
sudo apt update
sudo apt install -y build-essential cmake git pkg-config qt6-base-dev qt6-base-dev-tools libqt6charts6-dev
cd ~/Projects/Deadlock-Studio
./scripts/build.sh
./scripts/run_all_tests.sh
./scripts/run.sh
```

## 2. End-to-end deadlock scenario

1. Open **Graph Editor & Detection**.
2. Create two processes (`P0`, `P1`) and two resource types (`R0`, `R1`), each with one instance.
3. Add allocation `R0 → P0` and `R1 → P1`.
4. Add request `P0 → R1` and `P1 → R0`.
5. Run detection. The Graph module should report a two-process circular wait.
6. Banker imports the graph snapshot and publishes its authoritative matrices with the source graph model version. Recovery will only accept the report/snapshot pair when those model versions match.
7. Open **Recovery Manager**. Confirm the process table shows held resources and outstanding requests. Confirm the resource table shows total/available instances, preemptibility and release weights.
8. Choose termination or preemption and click **Compare strategies**. Both strategies are scored from the same snapshot. Adjust the five cost weights if desired.
9. Review the recommended victim. To override it, choose **Manual victim selection** and tick one or more processes.
10. For preemption, ensure at least one held resource is explicitly marked preemptible. Non-preemptible resources remain held.
11. Click **Execute recovery**. The worker runs in its own process group. The UI displays worker PID/group, elapsed time, whether the child was reaped and whether any group members remain.
12. Wait for the Banker acknowledgement. The graph is refreshed only after the authoritative Banker accepts the version-checked commit. The Recovery panel reports resolved/unresolved and enables another round only when required.
13. Inspect **Recovery History**. Export the JSON history, load a previously exported history, replay events with **Replay history** and **Step**, then choose **Return to live**. Replay is read-only.

## 3. Local demonstration

**Load deadlock demo** creates a deterministic two-process/two-resource deadlock inside the Recovery panel. It is explicitly local-only: comparing or executing this demo does not send a commit to Banker and does not refresh the graph. It is useful for testing victim scores and recovery behaviour before the team has a working Graph/Banker connection.

## 4. xv6 contribution

After pinning the same xv6-riscv commit used by the other members and applying Member 1/Member 2 patches first:

```bash
./scripts/apply_member3_xv6.sh /path/to/xv6-riscv
cd /path/to/xv6-riscv
make clean
make qemu
```

At the xv6 shell run `recovertest`. The patch and QEMU test are separate from the desktop application's build. See `xv6/README_MEMBER3.md` for the exact contract and verification status.
