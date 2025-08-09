
#include <SDL2/SDL.h>
#include <vector>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <functional>
#include <memory>
#include <atomic>
#include <iostream>
#include <random>
#include <chrono>

#ifndef TRACY_ENABLE
#define TRACY_ENABLE 1
#endif

#include <tracy/Tracy.hpp>

#ifdef _DEBUG
#pragma comment(lib, "SDL2maind")
#else
#pragma comment(lib, "SDL2main")
#endif

#define ENTITY_COUNT 20'000

// Forward declarations
class TaskSystem;
class RenderSystem;
class GameEngine;

// Task Node - represents a unit of work that can be executed
class TaskNode {
public:
    using TaskFunction = std::function<void()>;

    TaskNode(const std::string& name, TaskFunction func)
        : name_(name), task_func_(func), completed_(false) {
    }

    void execute() {
        ZoneScoped;
        task_func_();
        completed_ = true;
    }

    void addDependency(std::shared_ptr<TaskNode> dependency) {
        dependencies_.push_back(dependency);
    }

    bool canExecute() const {
        for (const auto& dep : dependencies_) {
            if (!dep->completed_) {
                return false;
            }
        }
        return true;
    }

    void reset() {
        completed_ = false;
    }

    const std::string& getName() const { return name_; }
    bool isCompleted() const { return completed_; }

private:
    std::string name_;
    TaskFunction task_func_;
    std::vector<std::shared_ptr<TaskNode>> dependencies_;
    std::atomic<bool> completed_;
};

// Thread Pool for executing tasks
class ThreadPool {
public:
    ThreadPool(size_t num_threads) : stop_(false) {
        for (size_t i = 0; i < num_threads; ++i) {
            workers_.emplace_back([this] {
                while (true) {
                    std::function<void()> task;
                    {
                        std::unique_lock<std::mutex> lock(queue_mutex_);
                        condition_.wait(lock, [this] { return stop_ || !tasks_.empty(); });

                        if (stop_ && tasks_.empty()) {
                            return;
                        }

                        task = std::move(tasks_.front());
                        tasks_.pop();
                    }
                    task();
                }
                });
        }
    }

    ~ThreadPool() {
        {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            stop_ = true;
        }
        condition_.notify_all();

        for (std::thread& worker : workers_) {
            worker.join();
        }
    }

    void enqueue(std::function<void()> task) {
        {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            if (stop_) {
                return;
            }
            tasks_.push(task);
        }
        condition_.notify_one();
    }

    size_t getQueueSize() {
        std::unique_lock<std::mutex> lock(queue_mutex_);
        return tasks_.size();
    }

private:
    std::vector<std::thread> workers_;
    std::queue<std::function<void()>> tasks_;
    std::mutex queue_mutex_;
    std::condition_variable condition_;
    bool stop_;
};

// Point data structure for rendering
struct Point {
    float x, y;
    Uint8 r, g, b, a;

    Point() = default;
    Point(float x, float y, Uint8 r = 255, Uint8 g = 255, Uint8 b = 255, Uint8 a = 255)
        : x(x), y(y), r(r), g(g), b(b), a(a) {
    }
};

// Render command for thread-safe rendering
struct RenderCommand {
    enum Type { POINT, CLEAR };
    Type type;
    Point point;

    RenderCommand(Type t) : type(t) {}
    RenderCommand(const Point& p) : type(POINT), point(p) {}
};

// Multithreaded render system
class RenderSystem {
public:
    RenderSystem(SDL_Renderer* renderer) : renderer_(renderer), should_stop_(false) {
        // Start render thread
        render_thread_ = std::thread(&RenderSystem::renderLoop, this);
    }

    ~RenderSystem() {
        should_stop_ = true;
        render_condition_.notify_all();
        if (render_thread_.joinable()) {
            render_thread_.join();
        }
    }

    void submitRenderCommand(const RenderCommand& cmd) {
        {
            std::lock_guard<std::mutex> lock(render_mutex_);
            render_commands_.push(cmd);
        }
        render_condition_.notify_one();
    }

    void clearScreen() {
        submitRenderCommand(RenderCommand(RenderCommand::CLEAR));
    }

    void drawPoint(const Point& point) {
        submitRenderCommand(RenderCommand(point));
    }

    void present() {
        {
            std::lock_guard<std::mutex> lock(render_mutex_);
            present_requested_ = true;
        }
        render_condition_.notify_one();

        // Wait for present to complete
        std::unique_lock<std::mutex> lock(present_mutex_);
        present_condition_.wait(lock, [this] { return !present_requested_; });
    }

private:
    void renderLoop() {
        ZoneScopedNC("RenderThread", tracy::Color::Blue1);

        while (!should_stop_) {
            std::unique_lock<std::mutex> lock(render_mutex_);
            render_condition_.wait(lock, [this] {
                return should_stop_ || !render_commands_.empty() || present_requested_;
                });

            if (should_stop_) break;

            ZoneScoped;

            // Process render commands
            while (!render_commands_.empty()) {
                RenderCommand cmd = render_commands_.front();
                render_commands_.pop();

                lock.unlock();
                executeRenderCommand(cmd);
                lock.lock();
            }

            // Handle present request
            {
                std::lock_guard<std::mutex> present_lock(present_mutex_);
                if (present_requested_) {
                    lock.unlock();
                    SDL_RenderPresent(renderer_);

                    present_requested_ = false;
                    present_condition_.notify_one();
                    lock.lock();
                }
            }
        }
    }

    void executeRenderCommand(const RenderCommand& cmd) {
        switch (cmd.type) {
        case RenderCommand::CLEAR:
            SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
            SDL_RenderClear(renderer_);
            break;

        case RenderCommand::POINT:
            SDL_SetRenderDrawColor(renderer_, cmd.point.r, cmd.point.g, cmd.point.b, cmd.point.a);
            SDL_RenderDrawPoint(renderer_, (int)cmd.point.x, (int)cmd.point.y);
            break;
        }
    }

    SDL_Renderer* renderer_;
    std::thread render_thread_;
    std::queue<RenderCommand> render_commands_;
    std::mutex render_mutex_;
    std::condition_variable render_condition_;
    std::atomic<bool> should_stop_;

    // Present synchronization
    std::mutex present_mutex_;
    std::condition_variable present_condition_;
    bool present_requested_ = false;
};

// Task System - manages task graph execution
class TaskSystem {
public:
    TaskSystem(size_t num_threads = std::thread::hardware_concurrency())
        : thread_pool_(num_threads) {
    }

    std::shared_ptr<TaskNode> createTask(const std::string& name, TaskNode::TaskFunction func) {
        auto task = std::make_shared<TaskNode>(name, func);
        tasks_.push_back(task);
        return task;
    }

    void executeTaskGraph() {
        ZoneScoped;
        // Reset all tasks
        for (auto& task : tasks_) {
            task->reset();
        }

        // Keep executing until all tasks are complete
        while (true) {
            bool all_complete = true;
            std::vector<std::shared_ptr<TaskNode>> ready_tasks;

            // Find all ready tasks
            for (auto& task : tasks_) {
                if (!task->isCompleted()) {
                    all_complete = false;
                    if (task->canExecute()) {
                        ready_tasks.push_back(task);
                    }
                }
            }

            if (all_complete) {
                break;
            }

            // Submit ready tasks
            for (auto& task : ready_tasks) {
                thread_pool_.enqueue([task]() {
                    task->execute();
                    });
            }

            // Wait a bit for tasks to complete
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }

    void clearTasks() {
        tasks_.clear();
    }

    size_t getTaskCount() const { return tasks_.size(); }

private:
    ThreadPool thread_pool_;
    std::vector<std::shared_ptr<TaskNode>> tasks_;
};

// Main Game Engine
class GameEngine {
public:
    GameEngine() : window_(nullptr), renderer_(nullptr), running_(false),
        task_system_(14), render_system_(nullptr) {
        points_.reserve(ENTITY_COUNT);
    }

    ~GameEngine() {
        cleanup();
    }

    bool initialize(const std::string& title, int width, int height) {
        if (SDL_Init(SDL_INIT_VIDEO) < 0) {
            std::cerr << "SDL initialization failed: " << SDL_GetError() << std::endl;
            return false;
        }

        window_ = SDL_CreateWindow(title.c_str(),
            SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
            width, height, SDL_WINDOW_SHOWN);
        if (!window_) {
            std::cerr << "Window creation failed: " << SDL_GetError() << std::endl;
            return false;
        }

        renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_ACCELERATED);
        if (!renderer_) {
            std::cerr << "Renderer creation failed: " << SDL_GetError() << std::endl;
            return false;
        }

        render_system_ = std::make_unique<RenderSystem>(renderer_);
        screen_width_ = width;
        screen_height_ = height;

        return true;
    }

    void run() {
        running_ = true;

        auto last_time = std::chrono::high_resolution_clock::now();

        while (running_) {
            FrameMark;

            auto current_time = std::chrono::high_resolution_clock::now();
            float delta_time = std::chrono::duration<float>(current_time - last_time).count();
            last_time = current_time;

            // Handle input on main thread (SDL requirement)
            handleInput();

            // Setup frame tasks (without input task)
            setupFrameTasks(delta_time);

            // Execute task graph
            task_system_.executeTaskGraph();

            // Present frame
            render_system_->present();

            // Clear tasks for next frame
            task_system_.clearTasks();

            // Cap frame rate
            std::this_thread::sleep_for(std::chrono::milliseconds(16)); // ~60 FPS
        }
    }

    void shutdown() {
        running_ = false;
    }

private:
    void setupFrameTasks(float delta_time) {
        // Update tasks (can run in parallel)
        auto update_physics = task_system_.createTask("UpdatePhysics", [this, delta_time]() {
            updatePhysics(delta_time);
            });

        auto update_animation = task_system_.createTask("UpdateAnimation", [this, delta_time]() {
            updateAnimation(delta_time);
            });

        auto update_ai = task_system_.createTask("UpdateAI", [this, delta_time]() {
            updateAI(delta_time);
            });

        // Render preparation task (depends on all updates)
        auto render_prep = task_system_.createTask("RenderPrep", [this]() {
            prepareRender();
            });

        render_prep->addDependency(update_physics);
        render_prep->addDependency(update_animation);
        render_prep->addDependency(update_ai);

        // Render task (depends on render prep)
        auto render_task = task_system_.createTask("Render", [this]() {
            render();
            });

        render_task->addDependency(render_prep);
    }

    void handleInput() {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                running_ = false;
            }
            else if (event.type == SDL_KEYDOWN) {
                if (event.key.keysym.sym == SDLK_ESCAPE) {
                    running_ = false;
                }
            }
        }
    }

    void updatePhysics(float delta_time) {
        ZoneScoped;
        // Simulate physics update
        static float physics_timer = 0.0f;
        physics_timer += delta_time;

        // Update point positions
        for (auto& point : points_) {
            point.x += sin(physics_timer + point.y * 0.01f) * 50.0f * delta_time;
            point.y += cos(physics_timer + point.x * 0.01f) * 50.0f * delta_time;

            // Wrap around screen
            if (point.x < 0) point.x = screen_width_;
            if (point.x > screen_width_) point.x = 0;
            if (point.y < 0) point.y = screen_height_;
            if (point.y > screen_height_) point.y = 0;
        }
    }

    void updateAnimation(float delta_time) {
        ZoneScoped;
        // Simulate animation update
        static float anim_timer = 0.0f;
        anim_timer += delta_time;

        // Update point colors
        for (auto& point : points_) {
            point.r = (Uint8)(128 + 127 * sin(anim_timer + point.x * 0.01f));
            point.g = (Uint8)(128 + 127 * sin(anim_timer + point.y * 0.01f));
            point.b = (Uint8)(128 + 127 * sin(anim_timer * 2.0f));
        }
    }

    void updateAI(float delta_time) {
        ZoneScoped;
        // Simulate AI update
        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_real_distribution<> dis(0.0, 1.0);

        // Occasionally add new points
        if (dis(gen) < 0.1f * delta_time && points_.size() < 1000) {
            points_.emplace_back(
                dis(gen) * screen_width_,
                dis(gen) * screen_height_,
                (Uint8)(dis(gen) * 255),
                (Uint8)(dis(gen) * 255),
                (Uint8)(dis(gen) * 255)
            );
        }
    }

    void prepareRender() {
        ZoneScoped;
        // Prepare render data - could involve culling, sorting, etc.
        // For now, just ensure we have some initial points
        if (points_.empty()) {
            std::random_device rd;
            std::mt19937 gen(rd());
            std::uniform_real_distribution<> dis(0.0, 1.0);

            for (int i = 0; i < ENTITY_COUNT; ++i) {
                points_.emplace_back(
                    dis(gen) * screen_width_,
                    dis(gen) * screen_height_,
                    (Uint8)(dis(gen) * 255),
                    (Uint8)(dis(gen) * 255),
                    (Uint8)(dis(gen) * 255)
                );
            }

            std::cout << "Generated " << points_.size() << " points" << std::endl;
        }
    }

    void render() {
        ZoneScoped;
        // Clear screen
        render_system_->clearScreen();

        // Draw all points
        for (const auto& point : points_) {
            render_system_->drawPoint(point);
        }
    }

    void cleanup() {
        render_system_.reset();

        if (renderer_) {
            SDL_DestroyRenderer(renderer_);
            renderer_ = nullptr;
        }

        if (window_) {
            SDL_DestroyWindow(window_);
            window_ = nullptr;
        }

        SDL_Quit();
    }

    SDL_Window* window_;
    SDL_Renderer* renderer_;
    std::unique_ptr<RenderSystem> render_system_;
    TaskSystem task_system_;
    std::atomic<bool> running_;

    std::vector<Point> points_;
    int screen_width_;
    int screen_height_;
};

// Main function
int main(int argc, char* argv[]) {
    GameEngine engine;

    if (!engine.initialize("Multithreaded SDL2 Game Engine", 800, 600)) {
        return -1;
    }

    std::cout << "Game started! Press ESC to exit." << std::endl;
    std::cout << "Hardware concurrency: " << std::thread::hardware_concurrency() << " threads" << std::endl;

    engine.run();

    std::cout << "Game ended." << std::endl;
    return 0;
}