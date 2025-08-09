#include <iostream>
#include <vector>
#include <memory>
#include <string>
#include <functional>

// Forward declarations
class Task;
class Method;
class PrimitiveTask;
class CompoundTask;

// World state similar to GOAP example
struct WorldState {
    bool hasFood = false;
    bool hasMedicine = false;
    bool isHealthy = false;
    bool isHungry = true;
    int energy = 100;

    void print() const {
        std::cout << "World State:\n";
        std::cout << "Has Food: " << hasFood << "\n";
        std::cout << "Has Medicine: " << hasMedicine << "\n";
        std::cout << "Is Healthy: " << isHealthy << "\n";
        std::cout << "Is Hungry: " << isHungry << "\n";
        std::cout << "Energy: " << energy << "\n";
    }
};

// Base Task class
class Task {
public:
    std::string name;
    explicit Task(std::string n) : name(std::move(n)) {}
    virtual ~Task() = default;
    virtual bool decompose(WorldState& state, std::vector<std::shared_ptr<Task>>& plan) = 0;
};

// Primitive tasks (actual actions)
class PrimitiveTask : public Task {
    std::function<bool(WorldState&)> precondition;
    std::function<void(WorldState&)> effect;

public:
    PrimitiveTask(const std::string& n,
        std::function<bool(WorldState&)> pre,
        std::function<void(WorldState&)> eff)
        : Task(n), precondition(std::move(pre)), effect(std::move(eff)) {
    }

    bool decompose(WorldState& state, std::vector<std::shared_ptr<Task>>& plan) override {
        if (precondition(state)) {
            effect(state);
            return true;
        }
        return false;
    }
};

// Method represents one way to accomplish a compound task
class Method {
public:
    std::string name;
    std::function<bool(WorldState&)> condition;
    std::vector<std::shared_ptr<Task>> subtasks;

    Method(std::string n,
        std::function<bool(WorldState&)> cond,
        std::vector<std::shared_ptr<Task>> tasks)
        : name(std::move(n)), condition(std::move(cond)), subtasks(std::move(tasks)) {
    }
};

// Compound tasks (tasks that can be broken down)
class CompoundTask : public Task {
    std::vector<Method> methods;

public:
    CompoundTask(const std::string& n) : Task(n) {}

    void addMethod(Method method) {
        methods.push_back(std::move(method));
    }

    bool decompose(WorldState& state, std::vector<std::shared_ptr<Task>>& plan) override {
        for (const auto& method : methods) {
            if (method.condition(state)) {
                WorldState tempState = state;
                bool success = true;
                std::vector<std::shared_ptr<Task>> tempPlan;

                for (const auto& subtask : method.subtasks) {
                    if (!subtask->decompose(tempState, tempPlan)) {
                        success = false;
                        break;
                    }
                }

                if (success) {
                    state = tempState;
                    plan.insert(plan.end(), method.subtasks.begin(), method.subtasks.end());
                    return true;
                }
            }
        }
        return false;
    }
};

// HTN Planner
class HTNPlanner {
public:
    bool createPlan(WorldState& state, std::shared_ptr<Task> rootTask, std::vector<std::shared_ptr<Task>>& plan) {
        return rootTask->decompose(state, plan);
    }

    void executePlan(std::vector<std::shared_ptr<Task>>& plan, WorldState& state) {
        std::cout << "\n=== Executing Plan ===\n";
        for (size_t i = 0; i < plan.size(); i++) {
            std::cout << "\nExecuting: " << plan[i]->name << "\n";
            plan[i]->decompose(state, plan);
            state.print();
        }
    }
};

int main() {
    // Create primitive tasks
    auto forageFood = std::make_shared<PrimitiveTask>(
        "Forage for Food",
        [](WorldState& s) { return s.energy >= 20; },
        [](WorldState& s) { s.hasFood = true; s.energy -= 20; }
    );

    auto eatFood = std::make_shared<PrimitiveTask>(
        "Eat Food",
        [](WorldState& s) { return s.hasFood && s.isHungry; },
        [](WorldState& s) { s.hasFood = false; s.isHungry = false; s.energy += 50; }
    );

    auto findMedicine = std::make_shared<PrimitiveTask>(
        "Find Medicine",
        [](WorldState& s) { return s.energy >= 30; },
        [](WorldState& s) { s.hasMedicine = true; s.energy -= 30; }
    );

    auto useMedicine = std::make_shared<PrimitiveTask>(
        "Use Medicine",
        [](WorldState& s) { return s.hasMedicine && !s.isHealthy; },
        [](WorldState& s) { s.hasMedicine = false; s.isHealthy = true; }
    );

    // Create compound tasks
    auto satisfyHunger = std::make_shared<CompoundTask>("Satisfy Hunger");
    satisfyHunger->addMethod(Method(
        "Get and Eat Food",
        [](WorldState& s) { return s.isHungry; },
        { forageFood, eatFood }
    ));

    auto restoreHealth = std::make_shared<CompoundTask>("Restore Health");
    restoreHealth->addMethod(Method(
        "Get and Use Medicine",
        [](WorldState& s) { return !s.isHealthy; },
        { findMedicine, useMedicine }
    ));

    // Create root task for survival
    auto survive = std::make_shared<CompoundTask>("Survive");
    survive->addMethod(Method(
        "Handle Basic Needs",
        [](WorldState& s) { return true; },
        { satisfyHunger, restoreHealth }
    ));

    // Create planner and initial state
    HTNPlanner planner;
    WorldState initialState;
    std::cout << "Initial State:\n";
    initialState.print();

    // Create and execute plan
    std::vector<std::shared_ptr<Task>> plan;
    if (planner.createPlan(initialState, survive, plan)) {
        std::cout << "\n=== Generated Plan ===\n";
        for (const auto& task : plan) {
            std::cout << "- " << task->name << "\n";
        }

        planner.executePlan(plan, initialState);
    }
    else {
        std::cout << "Failed to create plan!\n";
    }

    return 0;
}
