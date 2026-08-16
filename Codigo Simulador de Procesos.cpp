#include <iostream>
#include <vector>
#include <queue>
#include <memory>
#include <algorithm>
#include <iomanip>
#include <string>
#include <climits>

// ==========================================
// 1. ESTRUCTURAS Y CLASES BÁSICAS (PCB)
// ==========================================

enum class ProcessState {
    NUEVO,
    LISTO,
    EJECUCION,
    BLOQUEADO,
    TERMINADO
};

// Bloque de Control de Proceso (PCB)
struct PCB {
    int pid;
    int arrivalTime;
    int burstTime;
    int remainingTime;
    int priority;             // Menor valor = mayor prioridad
    int originalPriority;
    
    ProcessState state;

    int startTime;
    int completionTime;
    int turnaroundTime;
    int waitingTime;
    int responseTime;

    PCB(int id, int arrival, int burst, int prio)
        : pid(id), arrivalTime(arrival), burstTime(burst),
          remainingTime(burst), priority(prio), originalPriority(prio),
          state(ProcessState::NUEVO), startTime(-1), completionTime(0),
          turnaroundTime(0), waitingTime(0), responseTime(0) {}
};

// ==========================================
// 2. PATRÓN STRATEGY PARA ALGORITMOS
// ==========================================

class SchedulerStrategy {
public:
    virtual ~SchedulerStrategy() = default;
    virtual void schedule(std::vector<std::shared_ptr<PCB>>& processes) = 0;
    virtual std::string getName() const = 0;
};

// --- FCFS: First-Come, First-Served ---
class FCFSScheduler : public SchedulerStrategy {
public:
    std::string getName() const override { return "FCFS (First-Come, First-Served)"; }

    void schedule(std::vector<std::shared_ptr<PCB>>& processes) override {
        std::sort(processes.begin(), processes.end(), [](const std::shared_ptr<PCB>& a, const std::shared_ptr<PCB>& b) {
            return a->arrivalTime < b->arrivalTime;
        });

        int currentTime = 0;
        for (auto& proc : processes) {
            if (currentTime < proc->arrivalTime) {
                currentTime = proc->arrivalTime;
            }

            proc->state = ProcessState::EJECUCION;
            proc->startTime = currentTime;
            proc->responseTime = proc->startTime - proc->arrivalTime;
            
            currentTime += proc->burstTime;
            proc->remainingTime = 0;
            proc->completionTime = currentTime;
            proc->turnaroundTime = proc->completionTime - proc->arrivalTime;
            proc->waitingTime = proc->turnaroundTime - proc->burstTime;
            proc->state = ProcessState::TERMINADO;
        }
    }
};

// --- SJF: Shortest Job First (No Apropiativo) ---
class SJFScheduler : public SchedulerStrategy {
public:
    std::string getName() const override { return "SJF (Shortest Job First - No Apropiativo)"; }

    void schedule(std::vector<std::shared_ptr<PCB>>& processes) override {
        int currentTime = 0;
        int completed = 0;
        int n = static_cast<int>(processes.size());
        std::vector<bool> isCompleted(n, false);

        while (completed < n) {
            int idx = -1;
            int minBurst = INT_MAX;

            for (int i = 0; i < n; ++i) {
                if (processes[i]->arrivalTime <= currentTime && !isCompleted[i]) {
                    if (processes[i]->burstTime < minBurst) {
                        minBurst = processes[i]->burstTime;
                        idx = i;
                    } else if (processes[i]->burstTime == minBurst) {
                        if (processes[i]->arrivalTime < processes[idx]->arrivalTime) {
                            idx = i;
                        }
                    }
                }
            }

            if (idx != -1) {
                auto& proc = processes[idx];
                proc->state = ProcessState::EJECUCION;
                proc->startTime = currentTime;
                proc->responseTime = proc->startTime - proc->arrivalTime;
                
                currentTime += proc->burstTime;
                proc->remainingTime = 0;
                proc->completionTime = currentTime;
                proc->turnaroundTime = proc->completionTime - proc->arrivalTime;
                proc->waitingTime = proc->turnaroundTime - proc->burstTime;
                proc->state = ProcessState::TERMINADO;
                
                isCompleted[idx] = true;
                completed++;
            } else {
                currentTime++;
            }
        }
    }
};

// --- SRTF: Shortest Remaining Time First (SJF Apropiativo) ---
class SRTFScheduler : public SchedulerStrategy {
public:
    std::string getName() const override { return "SRTF (SJF Apropiativo)"; }

    void schedule(std::vector<std::shared_ptr<PCB>>& processes) override {
        int currentTime = 0;
        int completed = 0;
        int n = static_cast<int>(processes.size());

        while (completed < n) {
            int idx = -1;
            int minRemaining = INT_MAX;

            for (int i = 0; i < n; ++i) {
                if (processes[i]->arrivalTime <= currentTime && processes[i]->remainingTime > 0) {
                    if (processes[i]->remainingTime < minRemaining) {
                        minRemaining = processes[i]->remainingTime;
                        idx = i;
                    }
                }
            }

            if (idx != -1) {
                auto& proc = processes[idx];
                if (proc->startTime == -1) {
                    proc->startTime = currentTime;
                    proc->responseTime = proc->startTime - proc->arrivalTime;
                }

                proc->state = ProcessState::EJECUCION;
                proc->remainingTime--;
                currentTime++;

                if (proc->remainingTime == 0) {
                    proc->completionTime = currentTime;
                    proc->turnaroundTime = proc->completionTime - proc->arrivalTime;
                    proc->waitingTime = proc->turnaroundTime - proc->burstTime;
                    proc->state = ProcessState::TERMINADO;
                    completed++;
                } else {
                    proc->state = ProcessState::LISTO;
                }
            } else {
                currentTime++;
            }
        }
    }
};

// --- Round Robin (RR) ---
class RoundRobinScheduler : public SchedulerStrategy {
private:
    int quantum;
public:
    explicit RoundRobinScheduler(int q) : quantum(q) {}

    std::string getName() const override {
        return "Round Robin (RR) [Quantum = " + std::to_string(quantum) + "]";
    }

    void schedule(std::vector<std::shared_ptr<PCB>>& processes) override {
        int n = static_cast<int>(processes.size());
        
        // Ordenar procesos por tiempo de llegada
        std::sort(processes.begin(), processes.end(), [](const std::shared_ptr<PCB>& a, const std::shared_ptr<PCB>& b) {
            return a->arrivalTime < b->arrivalTime;
        });

        int currentTime = 0;
        int completed = 0;
        std::queue<std::shared_ptr<PCB>> readyQueue;
        std::vector<bool> inQueue(n, false);

        auto enqueueArrivals = [&](int time) {
            for (int i = 0; i < n; ++i) {
                if (processes[i]->arrivalTime <= time && processes[i]->remainingTime > 0 && !inQueue[i]) {
                    readyQueue.push(processes[i]);
                    processes[i]->state = ProcessState::LISTO;
                    inQueue[i] = true;
                }
            }
        };

        enqueueArrivals(currentTime);

        while (completed < n) {
            if (readyQueue.empty()) {
                currentTime++;
                enqueueArrivals(currentTime);
                continue;
            }

            auto proc = readyQueue.front();
            readyQueue.pop();

            if (proc->startTime == -1) {
                proc->startTime = currentTime;
                proc->responseTime = proc->startTime - proc->arrivalTime;
            }

            proc->state = ProcessState::EJECUCION;
            int execTime = std::min(quantum, proc->remainingTime);
            
            for (int t = 0; t < execTime; ++t) {
                currentTime++;
                proc->remainingTime--;
                enqueueArrivals(currentTime);
            }

            if (proc->remainingTime == 0) {
                proc->completionTime = currentTime;
                proc->turnaroundTime = proc->completionTime - proc->arrivalTime;
                proc->waitingTime = proc->turnaroundTime - proc->burstTime;
                proc->state = ProcessState::TERMINADO;
                completed++;
            } else {
                proc->state = ProcessState::LISTO;
                readyQueue.push(proc);
            }
        }
    }
};

// --- Prioridades con/sin Aging ---
class PriorityScheduler : public SchedulerStrategy {
private:
    bool preemptive;
    bool enableAging;
    int agingThreshold;

public:
    PriorityScheduler(bool isPreemptive, bool aging, int threshold = 5)
        : preemptive(isPreemptive), enableAging(aging), agingThreshold(threshold) {}

    std::string getName() const override {
        std::string mode = preemptive ? "Apropiativo" : "No Apropiativo";
        std::string agingStr = enableAging ? "con Aging" : "sin Aging";
        return "Prioridades (" + mode + ", " + agingStr + ")";
    }

    void schedule(std::vector<std::shared_ptr<PCB>>& processes) override {
        int currentTime = 0;
        int completed = 0;
        int n = static_cast<int>(processes.size());

        if (!preemptive) {
            std::vector<bool> isCompleted(n, false);
            std::vector<int> timeInReady(n, 0);

            while (completed < n) {
                int idx = -1;
                int highestPrio = INT_MAX;

                for (int i = 0; i < n; ++i) {
                    if (processes[i]->arrivalTime <= currentTime && !isCompleted[i]) {
                        if (processes[i]->priority < highestPrio) {
                            highestPrio = processes[i]->priority;
                            idx = i;
                        }
                    }
                }

                if (idx != -1) {
                    auto& proc = processes[idx];
                    proc->state = ProcessState::EJECUCION;
                    proc->startTime = currentTime;
                    proc->responseTime = proc->startTime - proc->arrivalTime;

                    currentTime += proc->burstTime;
                    proc->remainingTime = 0;
                    proc->completionTime = currentTime;
                    proc->turnaroundTime = proc->completionTime - proc->arrivalTime;
                    proc->waitingTime = proc->turnaroundTime - proc->burstTime;
                    proc->state = ProcessState::TERMINADO;

                    isCompleted[idx] = true;
                    completed++;

                    if (enableAging) {
                        for (int i = 0; i < n; ++i) {
                            if (processes[i]->arrivalTime <= currentTime && !isCompleted[i]) {
                                timeInReady[i] += proc->burstTime;
                                if (timeInReady[i] >= agingThreshold && processes[i]->priority > 0) {
                                    processes[i]->priority--;
                                    timeInReady[i] = 0;
                                }
                            }
                        }
                    }
                } else {
                    currentTime++;
                }
            }
        } else { // Apropiativo
            std::vector<int> waitTracker(n, 0);

            while (completed < n) {
                int idx = -1;
                int highestPrio = INT_MAX;

                for (int i = 0; i < n; ++i) {
                    if (processes[i]->arrivalTime <= currentTime && processes[i]->remainingTime > 0) {
                        if (processes[i]->priority < highestPrio) {
                            highestPrio = processes[i]->priority;
                            idx = i;
                        }
                    }
                }

                if (idx != -1) {
                    auto& proc = processes[idx];
                    if (proc->startTime == -1) {
                        proc->startTime = currentTime;
                        proc->responseTime = proc->startTime - proc->arrivalTime;
                    }

                    proc->state = ProcessState::EJECUCION;
                    proc->remainingTime--;
                    currentTime++;

                    if (enableAging) {
                        for (int i = 0; i < n; ++i) {
                            if (i != idx && processes[i]->arrivalTime <= currentTime && processes[i]->remainingTime > 0) {
                                waitTracker[i]++;
                                if (waitTracker[i] >= agingThreshold && processes[i]->priority > 0) {
                                    processes[i]->priority--;
                                    waitTracker[i] = 0;
                                }
                            }
                        }
                    }

                    if (proc->remainingTime == 0) {
                        proc->completionTime = currentTime;
                        proc->turnaroundTime = proc->completionTime - proc->arrivalTime;
                        proc->waitingTime = proc->turnaroundTime - proc->burstTime;
                        proc->state = ProcessState::TERMINADO;
                        completed++;
                    } else {
                        proc->state = ProcessState::LISTO;
                    }
                } else {
                    currentTime++;
                }
            }
        }
    }
};

// ==========================================
// 3. SIMULADOR Y REPORTE DE MÉTRICAS
// ==========================================

class MiniOSSimulator {
private:
    std::shared_ptr<SchedulerStrategy> scheduler;

public:
    void setScheduler(std::shared_ptr<SchedulerStrategy> newScheduler) {
        scheduler = newScheduler;
    }

    void runSimulation(const std::vector<PCB>& originalProcesses) {
        if (!scheduler) {
            std::cerr << "Error: No se ha seleccionado una estrategia de planificacion.\n";
            return;
        }

        std::vector<std::shared_ptr<PCB>> processes;
        for (const auto& p : originalProcesses) {
            processes.push_back(std::make_shared<PCB>(p));
        }

        scheduler->schedule(processes);

        // Reordenar por PID para mostrar en tabla ordenada
        std::sort(processes.begin(), processes.end(), [](const std::shared_ptr<PCB>& a, const std::shared_ptr<PCB>& b) {
            return a->pid < b->pid;
        });

        std::cout << "\n============================================================\n";
        std::cout << " RESULTADOS: " << scheduler->getName() << "\n";
        std::cout << "============================================================\n";
        std::cout << std::left << std::setw(6)  << "PID"
                  << std::setw(8)  << "Llegada"
                  << std::setw(8)  << "Rafaga"
                  << std::setw(8)  << "Prio"
                  << std::setw(8)  << "Inicio"
                  << std::setw(8)  << "Fin"
                  << std::setw(8)  << "T.Ret"
                  << std::setw(8)  << "T.Esp"
                  << std::setw(8)  << "T.Resp" << "\n";
        std::cout << "------------------------------------------------------------\n";

        double avgTurnaround = 0, avgWaiting = 0, avgResponse = 0;
        int maxCompletionTime = 0;

        for (const auto& p : processes) {
            std::cout << std::left << std::setw(6)  << p->pid
                      << std::setw(8)  << p->arrivalTime
                      << std::setw(8)  << p->burstTime
                      << std::setw(8)  << p->originalPriority
                      << std::setw(8)  << p->startTime
                      << std::setw(8)  << p->completionTime
                      << std::setw(8)  << p->turnaroundTime
                      << std::setw(8)  << p->waitingTime
                      << std::setw(8)  << p->responseTime << "\n";

            avgTurnaround += p->turnaroundTime;
            avgWaiting += p->waitingTime;
            avgResponse += p->responseTime;
            maxCompletionTime = std::max(maxCompletionTime, p->completionTime);
        }

        size_t totalProcesses = processes.size();
        avgTurnaround /= totalProcesses;
        avgWaiting /= totalProcesses;
        avgResponse /= totalProcesses;
        double throughput = static_cast<double>(totalProcesses) / maxCompletionTime;

        std::cout << "------------------------------------------------------------\n";
        std::cout << std::fixed << std::setprecision(2);
        std::cout << "METRICAS GENERALES:\n";
        std::cout << " * Tiempo de Retorno Promedio (Turnaround): " << avgTurnaround << " u.t.\n";
        std::cout << " * Tiempo de Espera Promedio (Waiting):    " << avgWaiting << " u.t.\n";
        std::cout << " * Tiempo de Respuesta Promedio (Response): " << avgResponse << " u.t.\n";
        std::cout << " * Throughput (Rendimiento):                " << throughput << " procesos/u.t.\n";
        std::cout << "============================================================\n\n";
    }
};

// ==========================================
// 4. PUNTO DE ENTRADA (MAIN)
// ==========================================

int main() {
    // Carga de trabajo de prueba (PID, Arrival, Burst, Priority)
    std::vector<PCB> workload = {
        PCB(1, 0, 8, 3),
        PCB(2, 1, 4, 1),
        PCB(3, 2, 9, 4),
        PCB(4, 3, 5, 2)
    };

    MiniOSSimulator simulator;

    // 1. FCFS
    simulator.setScheduler(std::make_shared<FCFSScheduler>());
    simulator.runSimulation(workload);

    // 2. SJF (No Apropiativo)
    simulator.setScheduler(std::make_shared<SJFScheduler>());
    simulator.runSimulation(workload);

    // 3. SRTF (SJF Apropiativo)
    simulator.setScheduler(std::make_shared<SRTFScheduler>());
    simulator.runSimulation(workload);

    // 4. Round Robin (Quantum = 3)
    simulator.setScheduler(std::make_shared<RoundRobinScheduler>(3));
    simulator.runSimulation(workload);

    // 5. Prioridades con Aging
    simulator.setScheduler(std::make_shared<PriorityScheduler>(true, true, 3));
    simulator.runSimulation(workload);

    return 0;
}
