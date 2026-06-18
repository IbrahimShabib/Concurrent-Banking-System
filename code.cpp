#include <iostream>
#include <thread>
#include <mutex>
#include <semaphore.h>
#include <condition_variable>
#include <queue>
#include <chrono>
#include <cstring>
#include <climits>
#include <unistd.h>
#include <sys/ipc.h>
#include <sys/msg.h>

using namespace std;

mutex coutMutex;
mutex balanceMutex;
sem_t depositSemaphore; 

// Account balances
double accounts[4] = {5000, 3000, 8000, 10000};
int accountIDs[4]  = {101, 102, 103, 104};

void safePrint(const char* msg) {
    lock_guard<mutex> lock(coutMutex);
    cout << msg << "\n";
}

void safePrint(const string& msg) {
    lock_guard<mutex> lock(coutMutex);
    cout << msg << "\n";
}

//THREADING & SYNCHRONIZATION

void depositWithSemaphore(const string& name, int accIndex, double amount) {
    sem_wait(&depositSemaphore);
    safePrint("  [SEM-WAIT] " + name + " acquired deposit slot.");
    this_thread::sleep_for(chrono::milliseconds(150));
    {
        lock_guard<mutex> lock(balanceMutex);
        accounts[accIndex] += amount;
        safePrint("  [DEPOSIT]  " + name + " deposited $" + to_string((int)amount) +
                  "  =>  Acc#" + to_string(accountIDs[accIndex]) +
                  " Balance: $" + to_string((int)accounts[accIndex]));
    }
    sem_post(&depositSemaphore);
    safePrint("  [SEM-POST] " + name + " released deposit slot.");
}

void withdrawWithMutex(const string& name, int accIndex, double amount) {
    lock_guard<mutex> lock(balanceMutex);
    if (accounts[accIndex] >= amount) {
        accounts[accIndex] -= amount;
        safePrint("  [WITHDRAW] " + name + " withdrew $" + to_string((int)amount) +
                  "  =>  Acc#" + to_string(accountIDs[accIndex]) +
                  " Balance: $" + to_string((int)accounts[accIndex]));
    } else {
        safePrint("  [DENIED]   " + name + " withdrawal FAILED - insufficient balance.");
    }
}

void corporatePayrollThread(const string& corpName, int empID, int accIndex, double salary) {
    this_thread::sleep_for(chrono::milliseconds(40 * empID));
    depositWithSemaphore(corpName + "-Payroll-Emp" + to_string(empID), accIndex, salary);
}

void runSynchronizationDemo() {
    cout << "\nTHREADING & SYNCHRONIZATION \n";
    sem_init(&depositSemaphore, 0, 2); // max 2 deposits at once

    cout << "  Initial Balances:\n";
    cout << "  Acc#101=$5000 | Acc#102=$3000 | Acc#103=$8000 | Acc#104=$10000\n\n";

    cout << "Regular Customers: Ibrahim and Zain\n";
    thread t1(depositWithSemaphore, "Ibrahim[Regular]", 0, 500.0);
    thread t2(withdrawWithMutex,    "Zain[Regular]",    0, 200.0);

    cout << "Premium Customer: Hammad \n";
    thread t3(depositWithSemaphore, "Hammad[Premium]", 1, 1000.0);

    cout << "VIP Customer: Aashir (highest priority)\n";
    thread t4(withdrawWithMutex, "Aashir[VIP]", 1, 500.0);

    cout << "Loan Applicant: Humd \n";
    thread t5(depositWithSemaphore, "Humd[LoanApplicant]", 2, 2000.0);

    cout << "Corporate Client: MegaCorp spawning 5 payroll threads \n";
    thread corp[5];
    for (int i = 0; i < 5; i++)
        corp[i] = thread(corporatePayrollThread, "MegaCorp", i + 1, 3, 300.0);

    t1.join(); t2.join(); t3.join(); t4.join(); t5.join();
    for (int i = 0; i < 5; i++) corp[i].join();

    cout << "\n  Final Balances:\n";
    for (int i = 0; i < 4; i++)
        cout << "  Acc#" << accountIDs[i] << " = $" << (int)accounts[i] << "\n";

    sem_destroy(&depositSemaphore);
}

// CPU SCHEDULING (FCFS, PRIORITY, ROUND ROBIN)

#define MAX_PROC 6

struct Process {
    const char* name;
    int arrival;
    int burst;
    int priority;
    int waiting;
    int turnaround;
    int remaining;
    int finish;
};

// Print Gantt chart from arrays
void printGantt(const char* names[], int times[], int count, int endTime) {
    cout << "\n  Gantt Chart:\n  |";
    for (int i = 0; i < count; i++)
        cout << " " << names[i] << "(t=" << times[i] << ") |";
    cout << " end=" << endTime << "\n";
}

void fcfs(Process procs[], int n) {
    cout << "\n FCFS\n";

    for (int i = 1; i < n; i++) {
        Process key = procs[i];
        int j = i - 1;
        while (j >= 0 && procs[j].arrival > key.arrival) {
            procs[j+1] = procs[j];
            j--;
        }
        procs[j+1] = key;
    }

    int time = 0;
    const char* gNames[MAX_PROC * 5];
    int gTimes[MAX_PROC * 5];
    int gCount = 0;

    for (int i = 0; i < n; i++) {
        if (time < procs[i].arrival) time = procs[i].arrival;
        procs[i].waiting    = time - procs[i].arrival;
        gNames[gCount] = procs[i].name;
        gTimes[gCount] = time;
        gCount++;
        time += procs[i].burst;
        procs[i].turnaround = time - procs[i].arrival;
        cout << "  | " << procs[i].name
             << "  Arr:" << procs[i].arrival
             << "  Burst:" << procs[i].burst
             << "  Wait:" << procs[i].waiting
             << "  TAT:" << procs[i].turnaround << "\n";
    }
    printGantt(gNames, gTimes, gCount, time);

    int totalW = 0, totalT = 0;
    for (int i = 0; i < n; i++) { totalW += procs[i].waiting; totalT += procs[i].turnaround; }
    cout << "  Avg Waiting: " << (float)totalW/n << "  |  Avg Turnaround: " << (float)totalT/n << "\n";
}

void priorityScheduling(Process procs[], int n) {
    cout << "\n PRIORITY SCHEDULING \n";
    cout << "  Priority levels: VIP=5  Premium=3  LoanApplicant=2  Regular=1\n";
    cout << "  VIP always goes first -> Regular customers may STARVE.\n";

    // Sort by priority descending (insertion sort)
    for (int i = 1; i < n; i++) {
        Process key = procs[i];
        int j = i - 1;
        while (j >= 0 && procs[j].priority < key.priority) {
            procs[j+1] = procs[j];
            j--;
        }
        procs[j+1] = key;
    }

    int time = 0;
    const char* gNames[MAX_PROC * 5];
    int gTimes[MAX_PROC * 5];
    int gCount = 0;

    for (int i = 0; i < n; i++) {
        procs[i].waiting    = time;
        gNames[gCount] = procs[i].name;
        gTimes[gCount] = time;
        gCount++;
        time += procs[i].burst;
        procs[i].turnaround = time;
        const char* starvTag = (procs[i].priority == 1 && procs[i].waiting > 5) ? "  *** STARVATION ***" : "";
        cout << "  | " << procs[i].name
             << "  P:" << procs[i].priority
             << "  Wait:" << procs[i].waiting
             << "  TAT:" << procs[i].turnaround << starvTag << "\n";
    }
    printGantt(gNames, gTimes, gCount, time);

    int totalW = 0, totalT = 0;
    for (int i = 0; i < n; i++) { totalW += procs[i].waiting; totalT += procs[i].turnaround; }
    cout << "  Avg Waiting: " << (float)totalW/n << "  |  Avg Turnaround: " << (float)totalT/n << "\n";
}

void roundRobin(Process procs[], int n, int quantum) {
    cout << "\n  ROUND ROBIN (Quantum=" << quantum << "\n";
    cout << "   Each customer gets equal time slice -> prevents starvation.\n";

    for (int i = 0; i < n; i++) procs[i].remaining = procs[i].burst;

    int time = 0, done = 0;
    int finishTime[MAX_PROC] = {};
    const char* gNames[MAX_PROC * 10];
    int gTimes[MAX_PROC * 10];
    int gCount = 0;

    while (done < n) {
        bool anyRan = false;
        for (int i = 0; i < n; i++) {
            if (procs[i].remaining > 0) {
                anyRan = true;
                gNames[gCount] = procs[i].name;
                gTimes[gCount] = time;
                gCount++;
                int run = (quantum < procs[i].remaining) ? quantum : procs[i].remaining;
                procs[i].remaining -= run;
                time += run;
                if (procs[i].remaining == 0) { finishTime[i] = time; done++; }
            }
        }
        if (!anyRan) break;
    }

    printGantt(gNames, gTimes, gCount, time);
    int totalW = 0, totalT = 0;
    for (int i = 0; i < n; i++) {
        procs[i].turnaround = finishTime[i] - procs[i].arrival;
        procs[i].waiting    = procs[i].turnaround - procs[i].burst;
        cout << "  | " << procs[i].name
             << "  Wait:" << procs[i].waiting
             << "  TAT:" << procs[i].turnaround << "\n";
        totalW += procs[i].waiting;
        totalT += procs[i].turnaround;
    }
    cout << " Avg Waiting: " << (float)totalW/n << "  |  Avg Turnaround: " << (float)totalT/n << "\n";
}

void runScheduling() {
    cout << "\nCPU SCHEDULING\n";
    cout << "  Each customer request is treated as a process.\n";

    Process procs[MAX_PROC] = {
        {"Aashir[VIP]",    0, 4, 5, 0, 0, 0, 0},
        {"Hammad[Premium]",1, 3, 3, 0, 0, 0, 0},
        {"Humd[Loan]",     2, 3, 2, 0, 0, 0, 0},
        {"Ibrahim[Reg]",   3, 5, 1, 0, 0, 0, 0},
        {"Zain[Reg]",      4, 2, 1, 0, 0, 0, 0},
        {"Ibrahim2[Reg]",  5, 3, 1, 0, 0, 0, 0},
    };

    Process p1[MAX_PROC], p2[MAX_PROC], p3[MAX_PROC];
    for (int i = 0; i < MAX_PROC; i++) { p1[i] = procs[i]; p2[i] = procs[i]; p3[i] = procs[i]; }

    fcfs(p1, MAX_PROC);
    priorityScheduling(p2, MAX_PROC);
    roundRobin(p3, MAX_PROC, 2);

}

// BANKER'S ALGORITHM

#define numCust 5
#define numRes  3

// Check if system is in safe state; fills safeSeq[] and returns true if safe
bool isSafe(int available[], int allocation[][numRes], int need[][numRes],
            int n, int safeSeq[]) {
    int work[numRes];
    bool finish[numCust] = {};
    for (int i = 0; i < numRes; i++) work[i] = available[i];

    int count = 0;
    while (count < n) {
        bool found = false;
        for (int i = 0; i < n; i++) {
            if (finish[i]) continue;
            bool canRun = true;
            for (int j = 0; j < numRes; j++)
                if (need[i][j] > work[j]) { canRun = false; break; }
            if (canRun) {
                for (int j = 0; j < numRes; j++) work[j] += allocation[i][j];
                finish[i] = true;
                safeSeq[count++] = i;
                found = true;
            }
        }
        if (!found) return false; // no safe sequence found
    }
    return true;
}

bool requestLoan(int available[], int allocation[][numRes], int need[][numRes],
                 int n, int cust, int request[]) {
    // Request must not exceed need or available
    for (int j = 0; j < numRes; j++)
        if (request[j] > need[cust][j] || request[j] > available[j]) return false;

    // Tentatively grant the request
    for (int j = 0; j < numRes; j++) {
        available[j]        -= request[j];
        allocation[cust][j] += request[j];
        need[cust][j]       -= request[j];
    }

    int seq[numCust];
    if (isSafe(available, allocation, need, n, seq)) return true;

    for (int j = 0; j < numRes; j++) {
        available[j]        += request[j];
        allocation[cust][j] -= request[j];
        need[cust][j]       += request[j];
    }
    return false;
}

void runBankersAlgorithm() {
    cout << "\nBANKER'S ALGORITHM\n";
    cout << "  Resources: [CPU_Credits, Memory_Units, Loan_Units]\n\n";

    int available[numRes] = {3, 3, 2};

    int allocation[numCust][numRes] = {
        {0, 1, 0},  // Ibrahim[Regular]
        {2, 0, 0},  // Zain[Regular]
        {3, 0, 2},  // Hammad[Premium]
        {2, 1, 1},  // Aashir[VIP]
        {0, 0, 2}   // Humd[LoanApplicant]
    };

    int maxNeed[numCust][numRes] = {
        {7, 5, 3},
        {3, 2, 2},
        {9, 0, 2},
        {2, 2, 2},
        {4, 3, 3}
    };

    int need[numCust][numRes];
    const char* names[numCust] = {
        "Ibrahim[Regular]", "Zain[Regular]",
        "Hammad[Premium]",  "Aashir[VIP]",
        "Humd[LoanApplicant]"
    };

    // Calculate need = max - allocation
    for (int i = 0; i < numCust; i++)
        for (int j = 0; j < numRes; j++)
            need[i][j] = maxNeed[i][j] - allocation[i][j];

    cout << "  Customer              Allocated    Max          Need\n";
    for (int i = 0; i < numCust; i++) {
        cout << "  " << names[i];
        // Pad spacing
        int len = 0;
        for (const char* c = names[i]; *c; c++) len++;
        for (int s = len; s < 22; s++) cout << " ";
        cout << "[" << allocation[i][0] << "," << allocation[i][1] << "," << allocation[i][2] << "]"
             << "        [" << maxNeed[i][0]  << "," << maxNeed[i][1]  << "," << maxNeed[i][2]  << "]"
             << "     [" << need[i][0] << "," << need[i][1] << "," << need[i][2] << "]\n";
    }
    cout << "  Available: [" << available[0] << "," << available[1] << "," << available[2] << "]\n\n";

    int safeSeq[numCust];
    bool safe = isSafe(available, allocation, need, numCust, safeSeq);
    cout << "  Initial System State: " << (safe ? "SAFE" : "UNSAFE") << "\n";
    if (safe) {
        cout << "  Safe Sequence: ";
        for (int i = 0; i < numCust; i++) {
            cout << names[safeSeq[i]];
            if (i + 1 < numCust) cout << " -> ";
        }
        cout << "\n";
    }

    cout << "\n  TEST 1 - Humd[LoanApplicant] requests [1,0,2] (expect: DENIED)\n";
    int req1[numRes] = {1, 0, 2};
    cout << "  Result: " << (requestLoan(available, allocation, need, numCust, 4, req1)
        ? "GRANTED - system stays SAFE"
        : "DENIED  - system would become UNSAFE") << "\n";

    cout << "\n  TEST 2 - Zain[Regular] requests [3,2,0] (expect: DENIED)\n";
    int req2[numRes] = {3, 2, 0};
    cout << "  Result: " << (requestLoan(available, allocation, need, numCust, 1, req2)
        ? "GRANTED - system stays SAFE"
        : "DENIED  - system would become UNSAFE") << "\n";

    cout << "\n  TEST 3 - Aashir[VIP] requests [0,1,0] (expect: GRANTED)\n";
    int req3[numRes] = {0, 1, 0};
    cout << "  Result: " << (requestLoan(available, allocation, need, numCust, 3, req3)
        ? "GRANTED - system stays SAFE"
        : "DENIED  - system would become UNSAFE") << "\n";

}

// IPC - MESSAGE QUEUE + PRODUCER-CONSUMER


struct MsgBuf {
    long mtype;
    char mtext[256];
};

mutex pcMutex;
condition_variable pcCV;
queue<string> sharedBuffer; // shared request buffer
bool allProduced = false;

void producerCustomer(const string& name, const string& request, int delayMs) {
    this_thread::sleep_for(chrono::milliseconds(delayMs));
    {
        unique_lock<mutex> lock(pcMutex);
        sharedBuffer.push("[" + name + "] " + request);
        safePrint("  [PRODUCER] " + name + " -> added: " + request);
    }
    pcCV.notify_one();
}

void consumerBankServer(int total) {
    int consumed = 0;
    while (consumed < total) {
        unique_lock<mutex> lock(pcMutex);
        pcCV.wait(lock, []{ return !sharedBuffer.empty() || allProduced; });
        if (sharedBuffer.empty()) continue;
        string req = sharedBuffer.front();
        sharedBuffer.pop();
        consumed++;
        lock.unlock();
        this_thread::sleep_for(chrono::milliseconds(60));
        safePrint("  [CONSUMER] Bank Server processed: " + req);
        safePrint("  [RESPONSE] Transaction Successful! (" +
                  to_string(consumed) + "/" + to_string(total) + ")");
    }
}

void runMessageQueueIPC() {
    cout << "\n Part A: POSIX Message Queue (Direct Request/Response)\n";

    key_t key = ftok("/tmp", 99);
    int msgID = msgget(key, 0666 | IPC_CREAT);
    if (msgID < 0) { cout << "  msgget failed\n"; return; }

    MsgBuf buf;

    const char* reqs[5] = {
        "Ibrahim: Deposit $500 to Acc#101",
        "Zain: Withdraw $300 from Acc#101",
        "Hammad: Deposit $1000 to Acc#102",
        "Aashir: Withdraw $500 from Acc#102",
        "Humd: Loan Request $2000 for Acc#103"
    };

    // Customers send all requests (mtype=1)
    for (int i = 0; i < 5; i++) {
        buf.mtype = 1;
        strncpy(buf.mtext, reqs[i], 255);
        buf.mtext[255] = '\0';
        msgsnd(msgID, &buf, sizeof(buf.mtext), 0);
        safePrint("  [SEND] Customer sent: " + string(reqs[i]));
    }

    // Bank server reads each request and sends back a reply (mtype=2)
    for (int i = 0; i < 5; i++) {
        msgrcv(msgID, &buf, sizeof(buf.mtext), 1, 0);
        string req(buf.mtext);
        string resp = "OK: " + req;
        buf.mtype = 2;
        strncpy(buf.mtext, resp.c_str(), 255);
        buf.mtext[255] = '\0';
        msgsnd(msgID, &buf, sizeof(buf.mtext), 0);
        msgrcv(msgID, &buf, sizeof(buf.mtext), 2, 0);
        safePrint("  [REPLY]  Server replied: " + string(buf.mtext));
    }

    msgctl(msgID, IPC_RMID, nullptr);
}

void runProducerConsumer() {
    cout << "\n Part B: Producer-Consumer Pattern\n";
    cout << "  5 customers (producers) push requests to a shared buffer.\n";
    cout << "  Bank server (consumer) processes one request at a time.\n\n";

    allProduced = false;
    while (!sharedBuffer.empty()) sharedBuffer.pop();

    const string pNames[5] = {
        "Ibrahim[Regular]", "Zain[Regular]",
        "Hammad[Premium]",  "Aashir[VIP]",
        "Humd[LoanApplicant]"
    };
    const string pReqs[5] = {
        "Deposit $400 to Acc#101",
        "Withdraw $100 from Acc#101",
        "Deposit $900 to Acc#102",
        "Withdraw $500 from Acc#102",
        "Loan Request $3000 to Acc#103"
    };

    int total = 5;
    thread consumer(consumerBankServer, total);

    thread producers[5];
    for (int i = 0; i < 5; i++)
        producers[i] = thread(producerCustomer, pNames[i], pReqs[i], i * 90);

    for (int i = 0; i < 5; i++) producers[i].join();

    {
        unique_lock<mutex> lock(pcMutex);
        allProduced = true;
    }
    pcCV.notify_all();
    consumer.join();

    cout << "\n  All " << total << " requests produced and consumed. Buffer empty.\n";
}

void runIPC() {
    cout << "\nIPC (MESSAGE QUEUE + PRODUCER-CONSUMER)\n";
    runMessageQueueIPC();
    runProducerConsumer();
}

// MEMORY MANAGEMENT (FIFO + LRU PAGE REPLACEMENT)

#define PAGE_REF_LEN 12
#define FRAME_COUNT  3

int fifoPageReplacement(int pages[], int len, int frameCount) {
    cout << "\n  [FIFO]\n  ";
    int frames[FRAME_COUNT];
    int order[FRAME_COUNT]; // tracks insertion order (oldest index)
    for (int i = 0; i < frameCount; i++) { frames[i] = -1; order[i] = 0; }

    int faults = 0;
    int oldest = 0; // index of the frame to replace next (circular)
    int filled = 0;

    for (int i = 0; i < len; i++) {
        int page = pages[i];
        bool hit = false;
        for (int f = 0; f < frameCount; f++)
            if (frames[f] == page) { hit = true; break; }

        if (!hit) {
            faults++;
            if (filled < frameCount) {
                frames[filled++] = page;
            } else {
                frames[oldest] = page;
                oldest = (oldest + 1) % frameCount; // next oldest slot
            }
            cout << "F[";
        } else {
            cout << "H[";
        }
        for (int f = 0; f < frameCount; f++)
            if (frames[f] != -1) cout << frames[f];
        cout << "] ";
    }

    float hitRatio = 1.0f - (float)faults / len;
    cout << "\n  Page Faults: " << faults
         << "  |  Hit Ratio: " << hitRatio << "\n";
    return faults;
}

// LRU page replacement
int lruPageReplacement(int pages[], int len, int frameCount) {
    cout << "\n  [LRU]\n  ";
    int frames[FRAME_COUNT];
    for (int i = 0; i < frameCount; i++) frames[i] = -1;

    int faults = 0;
    int filled = 0;

    for (int i = 0; i < len; i++) {
        int page = pages[i];
        bool hit = false;
        for (int f = 0; f < frameCount; f++)
            if (frames[f] == page) { hit = true; break; }

        if (!hit) {
            faults++;
            if (filled < frameCount) {
                frames[filled++] = page;
            } else {
                // Find least recently used page
                int lruPage = -1, lruTime = INT_MAX;
                for (int f = 0; f < frameCount; f++) {
                    for (int j = i - 1; j >= 0; j--) {
                        if (pages[j] == frames[f]) {
                            if (j < lruTime) { lruTime = j; lruPage = frames[f]; }
                            break;
                        }
                    }
                }
                // Replace lruPage with new page
                for (int f = 0; f < frameCount; f++)
                    if (frames[f] == lruPage) { frames[f] = page; break; }
            }
            cout << "F[";
        } else {
            cout << "H[";
        }
        for (int f = 0; f < frameCount; f++)
            if (frames[f] != -1) cout << frames[f];
        cout << "] ";
    }

    float hitRatio = 1.0f - (float)faults / len;
    cout << "\n  Page Faults: " << faults
         << "  |  Hit Ratio: " << hitRatio << "\n";
    return faults;
}

void runMemoryManagement() {
    cout << "\nMEMORY MANAGEMENT (PAGE REPLACEMENT) \n";
    cout << "  Each customer (Ibrahim,Zain,Hammad,Aashir,Humd) has\n";
    cout << "  account data + transaction history stored as memory pages.\n";
    cout << "  Bank has 3 frames. When full, a page must be evicted.\n";
    cout << "  F = Page Fault (page loaded from disk)  H = Hit (already in memory)\n";

    int pageRef[PAGE_REF_LEN] = {1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5};

    cout << "\n  Page Reference String: ";
    for (int i = 0; i < PAGE_REF_LEN; i++) cout << pageRef[i] << " ";
    cout << "\n  Frames Available: " << FRAME_COUNT << "\n";

    int fFaults = fifoPageReplacement(pageRef, PAGE_REF_LEN, FRAME_COUNT);
    int lFaults = lruPageReplacement(pageRef, PAGE_REF_LEN, FRAME_COUNT);

    cout << "  Algorithm  |  Page Faults  |  Performance   \n";
    cout << "  FIFO       |      " << fFaults << "         "
         << (1.0f - (float)fFaults/PAGE_REF_LEN) << "  hit ratio  \n";
    cout << "  LRU        |      " << lFaults << "       |  "
         << (1.0f - (float)lFaults/PAGE_REF_LEN) << "  hit ratio \n";
    cout << "  Winner: " << (lFaults <= fFaults ? "LRU " : "FIFO")
         << " (fewer page faults = less disk access)\n";
}

int main() {
    cout << "CONCURRENT BANKING SYSTEM\n";

    runSynchronizationDemo();

    runScheduling();

    runBankersAlgorithm();

    runIPC();

    runMemoryManagement();
    return 0;
}
