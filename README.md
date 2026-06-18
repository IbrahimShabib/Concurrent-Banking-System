# Concurrent Banking System

Scheduling - Synchronization - Deadlock Handling - IPC - Memory Management

A single C++ program that simulates a bank serving five customer types, built
to demonstrate five core Operating Systems concepts in one coherent codebase.
Every module prints structured logs to the console so its behavior can be
verified without a debugger.

**Course:** CL2006 - Operating Systems Lab, Spring 2026
**Institute:** National University of Computer and Emerging Sciences, Chiniot-Faisalabad Campus
**Section:** BS CS-4A
**Submitted to:** Mam Batisha Manhal
**Group members:** Ibrahim, Zain, Hammad

## Overview

The program models a bank where each transaction request is treated as a
concurrent unit of work. Five customer categories are used throughout the
simulation, each chosen to exercise a specific OS mechanism:

| Customer Type | Used to demonstrate |
| --- | --- |
| Regular (Ibrahim, Zain) | Mutex-protected concurrent deposits/withdrawals |
| Premium (Hammad) | Mid-level scheduling priority |
| VIP (Aashir) | Highest scheduling priority and starvation effects |
| Loan Applicant (Humd) | Resource requests evaluated by the Banker's Algorithm |
| Corporate (MegaCorp) | Multiple threads spawned per client (5 payroll threads) |

These same five identities are reused across every module - the same names
appear in the synchronization demo, the scheduling table, the Banker's
Algorithm, and the IPC demo - so the whole simulation reads as one continuous
story rather than five disconnected demos.

## Modules Implemented

### 1. Threading and Synchronization
Each customer request runs on its own `std::thread`. A `std::mutex`
(`balanceMutex`) wraps every read-modify-write of the shared `accounts[]`
array so balance updates are atomic. A counting semaphore
(`depositSemaphore`, initialized to 2) caps concurrent deposits at two, so a
third deposit thread blocks at `sem_wait()` until a slot is freed. A
corporate client (MegaCorp) spawns five staggered payroll threads to stress
the semaphore limit.

### 2. CPU Scheduling
Six simulated customer processes (with arrival time, burst time, and
priority) are scheduled three ways for direct comparison:
- **FCFS** - arrival-order execution, no preemption.
- **Priority** - VIP (5) > Premium (3) > Loan Applicant (2) > Regular (1); regular customers can starve.
- **Round Robin** (quantum = 2 ms) - equal time slices, eliminating starvation.

Each algorithm prints a Gantt chart plus per-process waiting time and
turnaround time, along with the averages.

### 3. Deadlock Handling - Banker's Algorithm
Loan requests are modeled as a resource-allocation problem across three
resource types: CPU Credits, Memory Units, and Loan Units. `isSafe()`
simulates whether all five customers' remaining needs can still be satisfied
in some order; `requestLoan()` tentatively grants a request, re-runs the
safety check, and rolls back if the resulting state would be unsafe. Three
test cases are run against the initial allocation table to show both denied
and granted requests.

### 4. Inter-Process Communication (IPC)
Two mechanisms are implemented:
- **Part A - System V message queue** (`msgget`/`msgsnd`/`msgrcv`): customers send requests with `mtype = 1`; the bank server reads each one, processes it, and replies with `mtype = 2`, simulating a synchronous request/response.
- **Part B - Producer-consumer pattern**: five customer threads (producers) push requests into a shared `std::queue<string>` guarded by a mutex and condition variable; a single bank-server thread (consumer) drains the queue one request at a time and exits cleanly once production finishes.

### 5. Memory Management - Page Replacement
Each customer's account data and transaction history are modeled as memory
pages. With only 3 physical frames available, the same 12-reference page
string is run through both FIFO and LRU replacement, and page faults / hit
ratios are computed and compared frame-by-frame.

## Project Structure

```
ConcurrentBankingSystem.cpp        Single-file implementation, organized into five sections
ConcurrentBankingSystem_ProjectReport.docx   Written report with design rationale and test cases
README.md                          This file
```

Function map inside `ConcurrentBankingSystem.cpp`:

| Section | Key functions |
| --- | --- |
| Synchronization | `depositWithSemaphore`, `withdrawWithMutex`, `corporatePayrollThread`, `runSynchronizationDemo` |
| Scheduling | `fcfs`, `priorityScheduling`, `roundRobin`, `runScheduling` |
| Deadlock handling | `isSafe`, `requestLoan`, `runBankersAlgorithm` |
| IPC | `runMessageQueueIPC`, `producerCustomer`, `consumerBankServer`, `runProducerConsumer`, `runIPC` |
| Memory management | `fifoPageReplacement`, `lruPageReplacement`, `runMemoryManagement` |

`main()` runs all five modules in sequence, in the order listed above.

## Build and Run

**Requirements:** a POSIX-compliant environment (Linux, or WSL on Windows) and
a C++ compiler with C++11 or later. The program uses `<thread>`, `<mutex>`,
`<condition_variable>`, `<semaphore.h>`, and System V IPC headers
(`<sys/ipc.h>`, `<sys/msg.h>`), all of which are part of the standard Linux
toolchain - no external libraries are required.

```bash
g++ -std=c++17 -pthread ConcurrentBankingSystem.cpp -o ConcurrentBankingSystem
./ConcurrentBankingSystem
```

The `-pthread` flag is required for `std::thread`, the mutex/condition
variable primitives, and the POSIX semaphore functions.

## Sample Output

Output is long (all five modules run back-to-back from a single `main()`).
Representative excerpts from an actual run:

**Synchronization**
```
THREADING & SYNCHRONIZATION
  Initial Balances:
  Acc#101=$5000 | Acc#102=$3000 | Acc#103=$8000 | Acc#104=$10000

  [SEM-WAIT] Ibrahim[Regular] acquired deposit slot.
  [WITHDRAW] Zain[Regular] withdrew $200  =>  Acc#101 Balance: $4800
  [DEPOSIT]  Ibrahim[Regular] deposited $500  =>  Acc#101 Balance: $5300
  ...
  Final Balances:
  Acc#101 = $5300
  Acc#102 = $3500
  Acc#103 = $10000
  Acc#104 = $11500
```

**Scheduling (FCFS)**
```
 FCFS
  | Aashir[VIP]  Arr:0  Burst:4  Wait:0  TAT:4
  | Hammad[Premium]  Arr:1  Burst:3  Wait:3  TAT:6
  | Humd[Loan]  Arr:2  Burst:3  Wait:5  TAT:8
  | Ibrahim[Reg]  Arr:3  Burst:5  Wait:7  TAT:12
  | Zain[Reg]  Arr:4  Burst:2  Wait:11  TAT:13
  | Ibrahim2[Reg]  Arr:5  Burst:3  Wait:12  TAT:15
  Avg Waiting: 6.33  |  Avg Turnaround: 9.67
```

**Banker's Algorithm**
```
BANKER'S ALGORITHM
  Initial System State: SAFE
  Safe Sequence: Zain[Regular] -> Aashir[VIP] -> Humd[LoanApplicant] -> Ibrahim[Regular] -> Hammad[Premium]

  TEST 1 - Humd[LoanApplicant] requests [1,0,2]
  Result: DENIED  - system would become UNSAFE

  TEST 3 - Aashir[VIP] requests [0,1,0]
  Result: GRANTED - system stays SAFE
```

**Memory Management**
```
  [FIFO]
  Page Faults: 9  |  Hit Ratio: 0.25

  [LRU]
  Page Faults: 10  |  Hit Ratio: 0.166667
  Winner: FIFO (fewer page faults = less disk access)
```

## Notes

- Because the synchronization and IPC demos run several threads
  concurrently, the exact interleaving of `[SEM-WAIT]`, `[DEPOSIT]`, and
  `[PRODUCER]`/`[CONSUMER]` log lines can vary slightly between runs; final
  account balances and computed metrics (waiting time, turnaround time, page
  faults) are deterministic and will not change.
- The Round Robin quantum (2 ms) and the page-replacement frame count (3) are
  set as constants near the top of their respective functions and can be
  adjusted to explore different scenarios.
- All core data (accounts, processes, the Banker's Algorithm allocation
  tables, page reference string) is stored in fixed-size C-style arrays
  rather than `std::vector`, per the assignment's implementation constraints.

## Summary

| Module | Mechanism | Result |
| --- | --- | --- |
| Synchronization | Mutex + Semaphore (limit = 2) | No race conditions; deposits rate-limited to 2 concurrent |
| CPU Scheduling | FCFS, Priority, Round Robin | Gantt charts and metrics computed; starvation shown under Priority, eliminated under Round Robin |
| Deadlock Handling | Banker's Algorithm (3 resource types) | Unsafe loan requests denied; safe requests granted |
| IPC | SysV Message Queue + Producer-Consumer | Full request/response logged; producer-consumer buffer drains cleanly |
| Memory Management | FIFO vs. LRU page replacement | Both algorithms compared on the same 12-reference page string |
