
#include <iostream>
#include <vector>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <functional>
#include <memory>
#include <chrono>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <future>
#include <iomanip>

class Task {
public:
	std::string name;
	std::function<void()> execute;
	std::atomic<bool> completed{ false };
	std::vector<std::string> dependencies;
	std::vector<std::string> dependents; // tasks that depend on this one

	Task(const std::string& n, std::function<void()> func)
		: name(n), execute(func) {
	}

	void reset() {
		completed.store(false);
	}
};

class ThreadPool {
private:
	std::vector<std::thread> workers;
	std::queue<std::function<void()>> tasks;
	std::mutex queueMutex;
	std::condition_variable condition;
	std::atomic<bool> stop{ false };

public:
	ThreadPool(size_t numThreads) {
		for (size_t i = 0; i < numThreads; ++i) {
			workers.emplace_back([this] {
				while (true) {
					std::function<void()> task;

					{
						std::unique_lock<std::mutex> lock(queueMutex);
						condition.wait(lock, [this] { return stop || !tasks.empty(); });

						if (stop && tasks.empty()) return;

						task = std::move(tasks.front());
						tasks.pop();
					}

					task();
				}
				});
		}
	}

	template<class F>
	void enqueue(F&& f) {
		{
			std::unique_lock<std::mutex> lock(queueMutex);
			if (stop) return;
			tasks.emplace(std::forward<F>(f));
		}
		condition.notify_one();
	}

	~ThreadPool() {
		{
			std::unique_lock<std::mutex> lock(queueMutex);
			stop = true;
		}
		condition.notify_all();

		for (std::thread& worker : workers) {
			worker.join();
		}
	}
};

struct TaskExecution {
	std::string taskName;
	size_t threadId;
	std::chrono::high_resolution_clock::time_point startTime;
	std::chrono::high_resolution_clock::time_point endTime;
	int level;
};

class MultiThreadedTaskScheduler {
private:
	std::unordered_map<std::string, std::shared_ptr<Task>> tasks;
	std::vector<std::vector<std::shared_ptr<Task>>> executionLevels; // tasks grouped by dependency level
	std::unique_ptr<ThreadPool> threadPool;
	size_t numThreads;
	bool isInitialized = false;

	std::mutex completionMutex;
	std::condition_variable completionCondition;

	// Timeline tracking
	std::vector<TaskExecution> lastTickExecutions;
	std::mutex timelineMutex;

public:
	MultiThreadedTaskScheduler(size_t threads = std::thread::hardware_concurrency())
		: numThreads(threads) {
		threadPool = std::make_unique<ThreadPool>(numThreads);
		std::cout << "Created thread pool with " << numThreads << " threads\n";
	}

	// Add a task to the scheduler
	void addTask(const std::string& name, std::function<void()> func) {
		tasks[name] = std::make_shared<Task>(name, func);
	}

	// Add dependency: taskName depends on dependencyName
	void addDependency(const std::string& taskName, const std::string& dependencyName) {
		if (tasks.find(taskName) == tasks.end() || tasks.find(dependencyName) == tasks.end()) {
			throw std::runtime_error("Task not found when adding dependency");
		}

		tasks[taskName]->dependencies.push_back(dependencyName);
		tasks[dependencyName]->dependents.push_back(taskName);
	}

	// Initialize the scheduler - creates execution levels for parallel processing
	bool initialize() {
		if (isInitialized) {
			std::cout << "Scheduler already initialized!\n";
			return true;
		}

		std::cout << "Initializing multi-threaded task scheduler...\n";

		// Create execution levels using modified topological sort
		std::unordered_map<std::string, int> inDegree;
		std::unordered_map<std::string, std::vector<std::string>> adjList;

		// Initialize
		for (const auto& [taskName, task] : tasks) {
			inDegree[taskName] = task->dependencies.size();
			adjList[taskName] = task->dependents;
		}

		// Group tasks by execution level (BFS-like approach)
		executionLevels.clear();
		std::queue<std::string> currentLevel;

		// Find all tasks with no dependencies (level 0)
		for (const auto& [taskName, degree] : inDegree) {
			if (degree == 0) {
				currentLevel.push(taskName);
			}
		}

		int level = 0;
		int totalProcessed = 0;

		while (!currentLevel.empty()) {
			std::vector<std::shared_ptr<Task>> levelTasks;
			std::queue<std::string> nextLevel;

			// Process all tasks at current level
			while (!currentLevel.empty()) {
				std::string taskName = currentLevel.front();
				currentLevel.pop();

				levelTasks.push_back(tasks[taskName]);
				totalProcessed++;

				// Update dependents
				for (const std::string& dependent : adjList[taskName]) {
					inDegree[dependent]--;
					if (inDegree[dependent] == 0) {
						nextLevel.push(dependent);
					}
				}
			}

			if (!levelTasks.empty()) {
				executionLevels.push_back(levelTasks);
				std::cout << "Level " << level << ": ";
				for (const auto& task : levelTasks) {
					std::cout << task->name << " ";
				}
				std::cout << "\n";
			}

			currentLevel = nextLevel;
			level++;
		}

		// Check for cycles
		if (totalProcessed != tasks.size()) {
			std::cout << "Error: Circular dependency detected!\n";
			return false;
		}

		isInitialized = true;
		std::cout << "Scheduler initialized with " << executionLevels.size() << " execution levels\n";
		return true;
	}

	// Execute all tasks level by level with parallel execution within each level
	void executeTick() {
		if (!isInitialized) {
			std::cout << "Error: Scheduler not initialized!\n";
			return;
		}

		// Reset completion flags and clear previous executions
		for (const auto& [name, task] : tasks) {
			task->reset();
		}

		{
			std::lock_guard<std::mutex> lock(timelineMutex);
			lastTickExecutions.clear();
		}

		auto tickStart = std::chrono::high_resolution_clock::now();

		// Execute each level
		for (size_t levelIdx = 0; levelIdx < executionLevels.size(); ++levelIdx) {
			const auto& level = executionLevels[levelIdx];

			if (level.empty()) continue;

			auto levelStart = std::chrono::high_resolution_clock::now();

			// Launch all tasks in this level concurrently
			std::atomic<int> completedCount{ 0 };

			for (const auto& task : level) {
				threadPool->enqueue([this, task, &completedCount, levelIdx, tickStart]() {
					auto taskStart = std::chrono::high_resolution_clock::now();

					task->execute();
					task->completed.store(true);

					auto taskEnd = std::chrono::high_resolution_clock::now();
					auto taskDuration = std::chrono::duration_cast<std::chrono::microseconds>(taskEnd - taskStart);

					// Record execution for timeline
					{
						std::lock_guard<std::mutex> lock(timelineMutex);
						lastTickExecutions.push_back({
							task->name,
							std::hash<std::thread::id>{}(std::this_thread::get_id()) % numThreads,
							taskStart,
							taskEnd,
							static_cast<int>(levelIdx)
							});
					}

					// Thread-safe output (though it might interleave)
					std::cout << "    [Level " << levelIdx << "] " << task->name
						<< " completed in " << taskDuration.count() << "μs (thread: "
						<< std::this_thread::get_id() << ")\n";

					completedCount.fetch_add(1);
					});
			}

			// Wait for all tasks in this level to complete
			while (completedCount.load() < static_cast<int>(level.size())) {
				std::this_thread::sleep_for(std::chrono::microseconds(10));
			}

			auto levelEnd = std::chrono::high_resolution_clock::now();
			auto levelDuration = std::chrono::duration_cast<std::chrono::microseconds>(levelEnd - levelStart);

			std::cout << "  Level " << levelIdx << " completed in " << levelDuration.count() << "μs\n";
		}

		auto tickEnd = std::chrono::high_resolution_clock::now();
		auto tickDuration = std::chrono::duration_cast<std::chrono::microseconds>(tickEnd - tickStart);

		std::cout << "Tick completed in " << tickDuration.count() << "μs\n";
	}

	// Get statistics about parallelization
	void printStatistics() const {
		if (!isInitialized) return;

		std::cout << "\n=== PARALLELIZATION STATISTICS ===\n";
		std::cout << "Total tasks: " << tasks.size() << "\n";
		std::cout << "Execution levels: " << executionLevels.size() << "\n";
		std::cout << "Thread pool size: " << numThreads << "\n";

		int maxParallelism = 0;
		for (size_t i = 0; i < executionLevels.size(); ++i) {
			int levelSize = executionLevels[i].size();
			maxParallelism = std::max(maxParallelism, levelSize);
			std::cout << "Level " << i << ": " << levelSize << " parallel tasks\n";
		}

		std::cout << "Max parallelism: " << maxParallelism << " tasks\n";
		std::cout << "Theoretical speedup: " << (maxParallelism > 0 ?
			std::min(static_cast<double>(numThreads), static_cast<double>(maxParallelism)) : 1.0) << "x\n";
	}

	// Print ASCII timeline showing task execution across threads
	void printTimeline() const {
		// std::scoped_lock<std::mutex> lock(timelineMutex);

		if (lastTickExecutions.empty()) {
			std::cout << "No execution data available. Run executeTick() first.\n";
			return;
		}

		// Find the earliest start time and latest end time
		auto minTime = lastTickExecutions[0].startTime;
		auto maxTime = lastTickExecutions[0].endTime;

		for (const auto& exec : lastTickExecutions) {
			if (exec.startTime < minTime) minTime = exec.startTime;
			if (exec.endTime > maxTime) maxTime = exec.endTime;
		}

		auto totalDuration = std::chrono::duration_cast<std::chrono::microseconds>(maxTime - minTime);
		const int timelineWidth = 80; // Characters wide

		std::cout << "\n=== EXECUTION TIMELINE ===\n";
		std::cout << "Total duration: " << totalDuration.count() << "μs\n";
		std::cout << "Scale: Each character = " << (totalDuration.count() / timelineWidth) << "μs\n\n";

		// Print time scale
		std::cout << "Time:  ";
		for (int i = 0; i <= timelineWidth; i += 10) {
			std::cout << std::setw(10) << std::left << (i * totalDuration.count() / timelineWidth);
		}
		std::cout << "\n";

		std::cout << "       ";
		for (int i = 0; i < timelineWidth; ++i) {
			if (i % 10 == 0) std::cout << "|";
			else if (i % 5 == 0) std::cout << "+";
			else std::cout << "-";
		}
		std::cout << "\n";

		// Create thread timelines
		std::vector<std::string> threadLines(numThreads, std::string(timelineWidth, ' '));
		std::vector<std::string> threadLabels(numThreads);

		// Color/character mappings for different levels
		std::vector<char> levelChars = { '#', '=', '*', '+', 'o', '~', '%', '@' };

		for (const auto& exec : lastTickExecutions) {
			size_t threadIdx = exec.threadId;
			if (threadIdx >= numThreads) continue;

			// Calculate position in timeline
			auto startOffset = std::chrono::duration_cast<std::chrono::microseconds>(exec.startTime - minTime);
			auto endOffset = std::chrono::duration_cast<std::chrono::microseconds>(exec.endTime - minTime);

			int startPos = (startOffset.count() * timelineWidth) / totalDuration.count();
			int endPos = (endOffset.count() * timelineWidth) / totalDuration.count();

			startPos = std::max(0, std::min(startPos, timelineWidth - 1));
			endPos = std::max(startPos, std::min(endPos, timelineWidth - 1));

			// Choose character based on level
			char taskChar = levelChars[exec.level % levelChars.size()];

			// Fill the timeline
			for (int pos = startPos; pos <= endPos; ++pos) {
				if (pos < timelineWidth) {
					threadLines[threadIdx][pos] = taskChar;
				}
			}

			// Add task label if there's space
			if (threadLabels[threadIdx].empty() || threadLabels[threadIdx].length() < 60) {
				if (!threadLabels[threadIdx].empty()) threadLabels[threadIdx] += ", ";
				threadLabels[threadIdx] += exec.taskName + std::string(1, taskChar);
			}
		}

		// Print thread timelines
		for (size_t i = 0; i < numThreads; ++i) {
			std::cout << "Thread" << i << ": " << threadLines[i] << "\n";
			if (!threadLabels[i].empty()) {
				std::cout << "        " << threadLabels[i] << "\n";
			}
		}

		// Print legend
		std::cout << "\nLegend:\n";
		for (size_t i = 0; i < executionLevels.size() && i < levelChars.size(); ++i) {
			std::cout << "  Level " << i << ": " << levelChars[i] << " (";
			for (size_t j = 0; j < executionLevels[i].size(); ++j) {
				if (j > 0) std::cout << ", ";
				std::cout << executionLevels[i][j]->name;
			}
			std::cout << ")\n";
		}
		std::cout << "\n";
	}

	void printDependencies() const {
		std::cout << "\n=== DEPENDENCY GRAPH ===\n";
		for (const auto& [taskName, task] : tasks) {
			std::cout << taskName << " depends on: ";
			if (task->dependencies.empty()) {
				std::cout << "none";
			}
			else {
				for (size_t i = 0; i < task->dependencies.size(); ++i) {
					std::cout << task->dependencies[i];
					if (i < task->dependencies.size() - 1) std::cout << ", ";
				}
			}
			std::cout << "\n";
		}
	}
};

// Enhanced game systems with variable execution times
class GameSystems {
public:
	static void updateInput() {
		std::this_thread::sleep_for(std::chrono::milliseconds(5)); // Simulate work
		std::cout << "      [Input] Processing input...\n";
	}

	static void updatePhysics() {
		std::this_thread::sleep_for(std::chrono::milliseconds(15)); // Heavier work
		std::cout << "      [Physics] Updating physics simulation...\n";
	}

	static void updateAI() {
		std::this_thread::sleep_for(std::chrono::milliseconds(12)); // Heavy work
		std::cout << "      [AI] Processing AI decisions...\n";
	}

	static void updateAnimation() {
		std::this_thread::sleep_for(std::chrono::milliseconds(8)); // Medium work
		std::cout << "      [Animation] Updating animations...\n";
	}

	static void updateAudio() {
		std::this_thread::sleep_for(std::chrono::milliseconds(6)); // Light work
		std::cout << "      [Audio] Processing audio...\n";
	}

	static void updateRendering() {
		std::this_thread::sleep_for(std::chrono::milliseconds(20)); // Heaviest work
		std::cout << "      [Rendering] Rendering frame...\n";
	}

	static void updateUI() {
		std::this_thread::sleep_for(std::chrono::milliseconds(4)); // Light work
		std::cout << "      [UI] Updating user interface...\n";
	}

	static void updateNetworking() {
		std::this_thread::sleep_for(std::chrono::milliseconds(7)); // Medium work
		std::cout << "      [Networking] Processing network messages...\n";
	}

	static void updateParticles() {
		std::this_thread::sleep_for(std::chrono::milliseconds(10)); // Medium work
		std::cout << "      [Particles] Updating particle systems...\n";
	}
};

int main() {
	// Use 4 threads for demonstration
	MultiThreadedTaskScheduler scheduler(4);

	// Add tasks
	scheduler.addTask("Input", GameSystems::updateInput);
	scheduler.addTask("Physics", GameSystems::updatePhysics);
	scheduler.addTask("AI", GameSystems::updateAI);
	scheduler.addTask("Animation", GameSystems::updateAnimation);
	scheduler.addTask("Audio", GameSystems::updateAudio);
	scheduler.addTask("Rendering", GameSystems::updateRendering);
	scheduler.addTask("UI", GameSystems::updateUI);
	scheduler.addTask("Networking", GameSystems::updateNetworking);
	scheduler.addTask("Particles", GameSystems::updateParticles);

	// Define dependencies
	scheduler.addDependency("Physics", "Input");
	scheduler.addDependency("AI", "Input");
	scheduler.addDependency("Networking", "Input");

	scheduler.addDependency("Animation", "Physics");
	scheduler.addDependency("Animation", "AI");
	scheduler.addDependency("Particles", "Physics");
	scheduler.addDependency("Audio", "AI");

	scheduler.addDependency("Rendering", "Animation");
	scheduler.addDependency("Rendering", "Particles");
	scheduler.addDependency("UI", "Rendering");
	scheduler.addDependency("UI", "Networking");

	// Print dependency information
	scheduler.printDependencies();

	// Initialize scheduler
	std::cout << "\n=== GAME INITIALIZATION ===\n";
	if (!scheduler.initialize()) {
		std::cout << "Failed to initialize scheduler!\n";
		return 1;
	}

	scheduler.printStatistics();

	// Run game ticks
	std::cout << "\n=== GAME LOOP ===\n";
	for (int tick = 1; tick <= 3; ++tick) {
		std::cout << "\nTick " << tick << ":\n";
		scheduler.executeTick();

		// Show timeline after each tick
		scheduler.printTimeline();

		std::cout << "\n";
	}

	return 0;
}