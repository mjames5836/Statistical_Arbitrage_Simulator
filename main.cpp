//============================================================================
// Name        : FinalProject.cpp
// Author      : Matthew James
// Description : Real-Time Statistical Arbitrage Simulator
//============================================================================

#include <iostream>
#include <iomanip>
#include <thread>
#include <chrono>
#include <cmath>
#include <array>
#include <atomic>
#include <pthread.h>
#include <sched.h>

// Shared Data Structure
struct SharedBuffer {
    double priceA = 100.0;
    double priceB = 100.0;
    double latestSpread = 0.0;
    double latestZScore = 0.0;
    int activeTrades = 0;
    double totalProfit = 0.0;
    int deadlineMisses = 0;
    pthread_mutex_t mutex;
};

SharedBuffer sharedMem;
pthread_mutex_t tradeMutex;
pthread_cond_t tradeCond = PTHREAD_COND_INITIALIZER;
std::atomic<bool> tradeTriggered{false};
double pendingZScore = 0.0;

void setRealtimePriority(pthread_t thread, int priority) {
    sched_param param;
    param.sched_priority = priority;
    if (pthread_setschedparam(thread, SCHED_FIFO, &param) != 0) {
        std::cerr << "Warning: Failed to set SCHED_FIFO \n";
    }
}

// Task 1: Market Data Generator
void marketDataGenerator() {
    double step = 0.1;
    auto nextWakeUp = std::chrono::steady_clock::now();

    while (true) {
        nextWakeUp += std::chrono::milliseconds(50);

        pthread_mutex_lock(&sharedMem.mutex);
        sharedMem.priceA += step;
        sharedMem.priceB += (step * 1.05) + (std::sin(sharedMem.priceA) * 0.15);
        if (sharedMem.priceA > 120.0 || sharedMem.priceA < 80.0) {
            step = -step;
        }
        pthread_mutex_unlock(&sharedMem.mutex);

        std::this_thread::sleep_until(nextWakeUp);
    }
}

// Task 2: Math Engine Analysis
void mathEngine() {
    std::array<double, 20> spreads{};
    size_t head = 0;
    size_t count = 0;
    auto nextWakeUp = std::chrono::steady_clock::now();

    while (true) {
        auto start = std::chrono::steady_clock::now();
        nextWakeUp += std::chrono::milliseconds(10);

        double pA = 0.0, pB = 0.0;
        pthread_mutex_lock(&sharedMem.mutex);
        pA = sharedMem.priceA;
        pB = sharedMem.priceB;
        pthread_mutex_unlock(&sharedMem.mutex);

        double currentSpread = pA - pB;
        spreads[head] = currentSpread;
        head = (head + 1) % spreads.size();
        if (count < spreads.size()) count++;

        double sum = 0.0;
        for (size_t i = 0; i < count; ++i) sum += spreads[i];
        double mean = sum / count;

        double sqSum = 0.0;
        for (size_t i = 0; i < count; ++i) sqSum += (spreads[i] - mean) * (spreads[i] - mean);
        double stdDev = std::sqrt(sqSum / count);
        if (stdDev < 0.01) stdDev = 0.01;

        double zScore = (currentSpread - mean) / stdDev;

        pthread_mutex_lock(&sharedMem.mutex);
        sharedMem.latestSpread = currentSpread;
        sharedMem.latestZScore = zScore;
        pthread_mutex_unlock(&sharedMem.mutex);

        if (count == spreads.size() && std::abs(zScore) > 2.5) {
            pthread_mutex_lock(&tradeMutex);
            pendingZScore = zScore;
            tradeTriggered.store(true);
            pthread_cond_signal(&tradeCond);
            pthread_mutex_unlock(&tradeMutex);
        }

        auto elapsed = std::chrono::steady_clock::now() - start;
        if (elapsed > std::chrono::milliseconds(10)) {
            pthread_mutex_lock(&sharedMem.mutex);
            sharedMem.deadlineMisses++;
            pthread_mutex_unlock(&sharedMem.mutex);
        }

        std::this_thread::sleep_until(nextWakeUp);
    }
}

// Task 3: Trade Order Execution
void tradeExecutionEngine() {
    while (true) {
        pthread_mutex_lock(&tradeMutex);
        while (!tradeTriggered.load()) {
            pthread_cond_wait(&tradeCond, &tradeMutex);
        }
        auto start = std::chrono::steady_clock::now();
        double z = pendingZScore;
        tradeTriggered.store(false);
        pthread_mutex_unlock(&tradeMutex);

        pthread_mutex_lock(&sharedMem.mutex);
        sharedMem.activeTrades++;
        sharedMem.totalProfit += std::abs(z) * 1.25;

        auto elapsed = std::chrono::steady_clock::now() - start;
        if (elapsed > std::chrono::milliseconds(5)) {
            sharedMem.deadlineMisses++;
        }
        pthread_mutex_unlock(&sharedMem.mutex);
    }
}

// Task 4: UI Dashboard Rendering
void uiDashboard() {
    auto nextWakeUp = std::chrono::steady_clock::now();
    std::cout << std::fixed << std::setprecision(2);

    while (true) {
        nextWakeUp += std::chrono::milliseconds(200);

        pthread_mutex_lock(&sharedMem.mutex);
        double pA = sharedMem.priceA;
        double pB = sharedMem.priceB;
        double spread = sharedMem.latestSpread;
        double zScore = sharedMem.latestZScore;
        int trades = sharedMem.activeTrades;
        double profit = sharedMem.totalProfit;
        int misses = sharedMem.deadlineMisses;
        pthread_mutex_unlock(&sharedMem.mutex);

        std::cout << "       Real-Time Statistical Arbitrage Simulator     \n";
        std::cout << "Price A:         " << std::setprecision(2) << pA << "\n";
        std::cout << "Price B:         " << std::setprecision(2) << pB << "\n";
        std::cout << "Spread:          " << std::setprecision(4) << spread << "\n";
        std::cout << "Z-Score:         " << std::setprecision(4) << zScore << "\n";
        std::cout << "Active Trades:   " << trades << "\n";
        std::cout << "Total Profit:    $ " << std::setprecision(2) << profit << "\n";
        std::cout << "Deadline Misses: " << misses << "\n";
        std::cout << "___________________________________________________\n";

        std::this_thread::sleep_until(nextWakeUp);
    }
}


int main() {
	pthread_mutexattr_t mattr;
	    pthread_mutexattr_init(&mattr);
	    pthread_mutexattr_setprotocol(&mattr, PTHREAD_PRIO_INHERIT);

	    pthread_mutex_init(&sharedMem.mutex, &mattr);
	    pthread_mutex_init(&tradeMutex, &mattr);
	    pthread_mutexattr_destroy(&mattr);

	    std::thread t1(marketDataGenerator);
    std::thread t2(mathEngine);
    std::thread t3(tradeExecutionEngine);
    std::thread t4(uiDashboard);

    setRealtimePriority(t1.native_handle(), 40); // Task 1: Medium
    setRealtimePriority(t2.native_handle(), 60); // Task 2: High
    setRealtimePriority(t3.native_handle(), 80); // Task 3: Highest
    setRealtimePriority(t4.native_handle(), 20); // Task 4: Lowest

    t1.join();
    t2.join();
    t3.join();
    t4.join();

    return 0;
}
