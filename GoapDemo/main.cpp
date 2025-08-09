#include <iostream>
#include <vector>
#include <set>
#include <unordered_map>
#include <string>
#include <sstream>
#include <memory>
#include <algorithm>
#include <chrono>
#include <random>
#include <iomanip>
#include <cassert>
#include <queue>

#define DEBUG_PLAN 0

class Bench
{
public:
	// Constructor
	explicit Bench(
		const std::string& name = "Unnamed Benchmark",
		bool print = true
	) : m_name(name), m_print(print)
	{
		start = std::chrono::high_resolution_clock::now();
	}

	// Destructor - calculates and optionally prints duration
	~Bench()
	{
		auto end = std::chrono::high_resolution_clock::now();
		auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);

		if (m_print)
		{
			std::cout << "Benchmark [" << m_name << "]: "
				<< duration.count() << " ms" << std::endl;
		}
	}

private:
	std::chrono::high_resolution_clock::time_point start;
	std::string m_name;
	bool m_print;
};

// Forward declarations
struct Action;
struct WorldState;

class NoCopy
{
protected:
	NoCopy() = default;
	~NoCopy() = default;

	NoCopy(const NoCopy&) = delete;
	NoCopy& operator=(const NoCopy&) = delete;
};

struct Symbol
{
	union
	{
		float fValue;
		int iValue;
		bool bValue;
		void* ptrValue = nullptr;
	};
};

using symbol_map = std::unordered_map<std::string, Symbol>;

struct WorldState
{
	std::unordered_map<std::string, bool> db;

	bool operator==(const WorldState& other) const
	{
		return db == other.db;
	}
};

std::string WorldStateToString(const WorldState& state)
{
	std::stringstream ss;
	for (const auto& [key, value] : state.db)
	{
		ss << key << ":" << value << ";";
	}
	return ss.str();
}

void WorldStatePrint(const WorldState& state)
{
	std::cout << "WorldState: \n" << WorldStateToString(state) << "\n";
}

// ACTION: Describes preconditions and effects
struct Action
{
	Action() = default;
	explicit Action(std::string&& inName, int inCost)
	{
		name = std::move(inName);
		cost = inCost;
	}

	std::unordered_map<std::string, bool> pre;
	std::unordered_map<std::string, bool> eff;
	std::string name = {};
	int cost = 0;

private:
};

std::shared_ptr<Action> MakeAction(std::string&& name, int cost)
{
	return std::make_unique<Action>(std::move(name), cost);
}

void ActionAddPrecondition(Action& action, const std::string& name, bool value)
{
	action.pre.insert(std::make_pair(name, value));
}

void ActionAddEffect(Action& action, const std::string& name, bool value)
{
	action.eff.insert(std::make_pair(name, value));
}

void ActionPrint(const Action& action)
{
	std::cout << "Name: [" << action.cost << "] " << action.name << "\n";
	std::cout << "Preconditions: \n";
	for (const auto& kvp : action.pre)
	{
		std::cout << "K: " << kvp.first << " - V: " << kvp.second << "\n";
	}
	std::cout << "Effects: \n";
	for (const auto& kvp : action.eff)
	{
		std::cout << "K: " << kvp.first << " - V: " << kvp.second << "\n";
	}
}

void ActionApplyEffect(const Action& action, WorldState& inOutState)
{
	for (const auto& effect : action.eff)
	{
		inOutState.db[effect.first] = effect.second;
	}
}

bool ActionMeetsPreconditions(const Action& action, const WorldState& state)
{
	for (const auto& [key, value] : action.pre)
	{
		auto it = state.db.find(key);
		if (it == state.db.end() || it->second != value)
		{
			return false;
		}
	}
	return true;
}

// GOAL: Describes desired state
struct Goal
{
	explicit Goal(std::string&& inName) { name = std::move(inName); }

	std::unordered_map<std::string, bool> satisfactions;
	std::string name = {};
};

std::unique_ptr<Goal> MakeGoal(std::string&& name)
{
	return std::make_unique<Goal>(std::move(name));
}

void GoalAddSatisfaction(Goal& goal, const std::string& key, bool value)
{
	goal.satisfactions.insert(std::make_pair(key, value));
}

void WorldStateApplyActionEffects(WorldState& state, const Action& action)
{
	for (auto& kvp : action.eff)
	{
		state.db[kvp.first] = kvp.second;
	}
}

float GoalDistanceToState(const Goal& goal, const WorldState& state)
{
	float distance = 0.0f;
	for (const auto& [key, desiredValue] : goal.satisfactions)
	{
		auto it = state.db.find(key);
		if (it == state.db.end() || it->second != desiredValue)
		{
			distance += 1.0f;
		}
	}
	return distance;
}

std::string PlanToString(const std::vector<Action>& actions)
{
	std::stringstream ss;
	for (const auto& action : actions)
	{
		ss << action.name << ":" << action.cost << ";";
	}
	return ss.str();
}

std::vector<int> Plan(const Goal& goal, WorldState& state, std::vector<std::unique_ptr<Action>>& actions)
{
	struct PlanNode
	{
		WorldState state;
		std::vector<int> plan;
		float g_cost; // running cost
		float h_cost; // heuristic cost
		float f_cost; // f
	};

	struct PlanNodeSort
	{
		bool operator()(const PlanNode& a, const PlanNode& b) const
		{
			return (a.g_cost + a.h_cost) > (b.g_cost + b.h_cost);
		}
	};

	std::priority_queue<PlanNode, std::vector<PlanNode>> openList;
	std::set<std::string> closedList; // Track visited states

	// Start node
	openList.push_back({state, {}, 0.0f, GoalDistanceToState(goal, state)});

	while (!openList.empty())
	{
		// sort by f score.
		std::sort(openList.begin(), openList.end(), PlanNodeSort());

		PlanNode current = openList.back();
		openList.erase(openList.end() - 1);

#if DEBUG_PLAN
		std::cout << "- Plan: " << PlanToString(current.plan) << "\n";
		std::cout << "-- Resulting State: " << WorldStateToString(current.state) << " | cost(" << current.g_cost << ")\n";
#endif

		// Check if goal reached
		if (GoalDistanceToState(goal, current.state) <= 0.0f)
		{
			return current.plan;
		}

		// Add current state to closed list
		std::string stateKey = WorldStateToString(current.state);
		if (closedList.find(stateKey) != closedList.end())
		{
			continue;
		}
		closedList.insert(stateKey);

		// Try each action
		for (size_t i = 0; i < actions.size(); ++i)
		{
			const auto& action = actions[i];
			if (ActionMeetsPreconditions(*action, current.state))
			{
				// Create new state
				WorldState newState = current.state;

				// Apply Action effects to new state
				ActionApplyEffect(*action, newState);

				// Calculate Costs
				const float g = current.g_cost + static_cast<float>(action->cost);
				const float h = GoalDistanceToState(goal, newState);

				auto newPlan = current.plan;
				newPlan.push_back((int)i);

				openList.push_back({newState, newPlan, g, h});
			}
		}
	}

	return {}; // No plan found
}


struct BenchmarkResult
{
	double planning_time_ms;
	int plan_length;
	int plan_total_cost;
	bool plan_found;
	int states_explored;
};

class GOAPBenchmark
{
private:
	// Track states explored during planning
	static int states_explored;

	static WorldState generateRandomState(int num_conditions)
	{
		std::random_device rd;
		std::mt19937 gen(rd());
		std::uniform_int_distribution<> dis(0, 1);

		WorldState state;
		std::vector<std::string> possible_conditions = {
			"kTargetIsDead", "kWeaponArmed", "kWeaponLoaded", "kAtLocation",
			"kStamina", "kHasRadio", "kHasPistolAmmo", "kHasRifleAmmo",
			"kHasSniperAmmo", "kHasRifle", "kHasSniper", "kAccuracyIncreased",
			"kHasHighGround", "kHasCover", "kIsStealthy", "kInVehicle",
			"kVehicleRunning", "kSupportAvailable", "kTargetMarked", "kIsProne"
		};

		// Randomly select and set conditions
		for (int i = 0; i < num_conditions; i++)
		{
			int idx = gen() % possible_conditions.size();
			state.db[possible_conditions[idx]] = dis(gen) == 1;
		}

		return state;
	}

public:
	static BenchmarkResult runSingleTest(const Goal& goal, WorldState& initial_state, std::vector<std::unique_ptr<Action>>& actions)
	{
		states_explored = 0;
		BenchmarkResult result;

		// Measure planning time
		auto start = std::chrono::high_resolution_clock::now();
		auto plan = Plan(goal, initial_state, actions);
		auto end = std::chrono::high_resolution_clock::now();

		// Calculate metrics
		result.planning_time_ms = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() / 1000.0;
		result.plan_found = !plan.empty();
		result.plan_length = plan.size();
		result.states_explored = states_explored;

		// Calculate total plan cost
		result.plan_total_cost = 0;
		for (const int& actionIndex : plan)
		{
			result.plan_total_cost += actions[actionIndex]->cost;
		}

		return result;
	}

	static void runScalabilityTest(const std::vector<std::unique_ptr<Action>>& actions)
	{
		std::cout << "\nScalability Test Results:\n";
		std::cout << "Actions | Conditions | Avg Time (ms) | Success Rate | Avg Plan Length\n";
		std::cout << "--------|------------|---------------|--------------|----------------\n";

		const int NUM_TRIALS = 1;

		// Test different numbers of actions and conditions
		for (int num_actions = 5; num_actions <= actions.size(); num_actions += 10)
		{
			for (int num_conditions = 5; num_conditions <= 10; num_conditions += 5)
			{
				double total_time = 0;
				int successful_plans = 0;
				int total_plan_length = 0;

				std::vector<std::unique_ptr<Action>> subset_actions(actions.begin(), actions.begin() + num_actions);

				for (int trial = 0; trial < NUM_TRIALS; trial++)
				{
					// Generate random initial state and goal
					WorldState initial_state = generateRandomState(num_conditions);
					std::unique_ptr<Goal> goal = MakeGoal("RandomGoal");
					GoalAddSatisfaction(*goal, "kTargetIsDead", true);

					auto result = runSingleTest(*goal, initial_state, subset_actions);

					if (result.plan_found)
					{
						total_time += result.planning_time_ms;
						total_plan_length += result.plan_length;
						successful_plans++;
					}
				}

				if (successful_plans > 0)
				{
					double avg_time = total_time / successful_plans;
					double success_rate = (successful_plans * 100.0) / NUM_TRIALS;
					double avg_plan_length = static_cast<double>(total_plan_length) / successful_plans;

					std::cout << std::setw(7) << num_actions << " | "
						<< std::setw(9) << num_conditions << " | "
						<< std::setw(12) << std::fixed << std::setprecision(2) << avg_time << " | "
						<< std::setw(11) << success_rate << "% | "
						<< std::setw(13) << avg_plan_length << "\n";
				}
			}
		}
	}

	static void runCorrectnessTests()
	{
		std::cout << "\nCorrectness Test Results:\n";

		// Test Case 1: Simple weapon equip and shoot
		{
			WorldState state;
			state.db["kWeaponArmed"] = false;
			state.db["kWeaponLoaded"] = false;
			state.db["kTargetIsDead"] = false;

			std::unique_ptr<Goal> goal = MakeGoal("SimpleKill");
			GoalAddSatisfaction(*goal, "kTargetIsDead", true);

			std::vector<std::unique_ptr<Action>> actions = {
				std::move(MakeAction("EquipWeapon", 1)),
				std::move(MakeAction("LoadWeapon", 1)),
				std::move(MakeAction("Shoot", 1))
			};

			auto result = runSingleTest(*goal, state, actions);
			assert(result.plan_found && "Simple weapon test failed");
			assert(result.plan_length == 3 && "Incorrect plan length");
		}

		// Add more specific test cases...

		std::cout << "All correctness tests passed!\n";
	}
};

int GOAPBenchmark::states_explored = 0;


int main(int argc, char* argv[])
{
	Bench B("Main");

	std::unique_ptr<Goal> killEnemy = MakeGoal("KillEnemy");
	GoalAddSatisfaction(*killEnemy, "kTargetIsDead", true);

	std::unique_ptr<Action> attack = MakeAction("Attack", 4);
	ActionAddPrecondition(*attack, "kWeaponArmed", true);
	ActionAddPrecondition(*attack, "kWeaponLoaded", true);
	ActionAddEffect(*attack, "kTargetIsDead", true);

	std::unique_ptr<Action> attackFromCover = MakeAction("AttackFromCover", 1);
	ActionAddPrecondition(*attackFromCover, "kHasCover", true);
	ActionAddPrecondition(*attackFromCover, "kWeaponArmed", true);
	ActionAddPrecondition(*attackFromCover, "kWeaponLoaded", true);
	ActionAddEffect(*attackFromCover, "kTargetIsDead", true);

	std::unique_ptr<Action> attackFromVehicle = MakeAction("AttackFromVehicle", 1);
	ActionAddPrecondition(*attackFromVehicle, "kAtObject", true);
	ActionAddPrecondition(*attackFromVehicle, "kWeaponArmed", true);
	ActionAddPrecondition(*attackFromVehicle, "kWeaponLoaded", true);
	ActionAddEffect(*attackFromVehicle, "kTargetIsDead", true);

	std::unique_ptr<Action> goTo = MakeAction("GoTo", 2);
	ActionAddPrecondition(*goTo, "kDestination", true);
	ActionAddEffect(*goTo, "kAtObject", true);

	std::unique_ptr<Action> useObject = MakeAction("UseObject", 2);
	ActionAddPrecondition(*useObject, "kAtObject", true);
	ActionAddEffect(*useObject, "kHasCover", true); // flips object to the side to create cover.

	std::unique_ptr<Action> equipWeapon = MakeAction("EquipWeapon", 1);
	ActionAddEffect(*equipWeapon, "kWeaponArmed", true);

	std::unique_ptr<Action> reloadWeapon = MakeAction("ReloadWeapon", 1);
	ActionAddPrecondition(*reloadWeapon, "kWeaponArmed", true);
	ActionAddEffect(*reloadWeapon, "kWeaponLoaded", true);

	// Basic movement and positioning actions
	std::unique_ptr<Action> sprint = MakeAction("Sprint", 3);
	ActionAddEffect(*sprint, "kAtLocation", true);
	ActionAddEffect(*sprint, "kStamina", false);

	std::unique_ptr<Action> walk = MakeAction("Walk", 5);
	ActionAddEffect(*walk, "kAtLocation", true);

	std::unique_ptr<Action> crouch = MakeAction("Crouch", 1);
	ActionAddEffect(*crouch, "kIsCrouched", true);
	ActionAddEffect(*crouch, "kIsStealthy", true);

	std::unique_ptr<Action> prone = MakeAction("Prone", 2);
	ActionAddEffect(*prone, "kIsProne", true);
	ActionAddEffect(*prone, "kIsStealthy", true);
	ActionAddEffect(*prone, "kAccuracyIncreased", true);

	// Cover and stealth actions
	std::unique_ptr<Action> findCover = MakeAction("FindCover", 2);
	ActionAddPrecondition(*findCover, "kAtLocation", true);
	ActionAddEffect(*findCover, "kHasCover", true);

	std::unique_ptr<Action> enterBuilding = MakeAction("EnterBuilding", 3);
	ActionAddPrecondition(*enterBuilding, "kAtLocation", true);
	ActionAddEffect(*enterBuilding, "kInsideBuilding", true);
	ActionAddEffect(*enterBuilding, "kHasCover", true);

	std::unique_ptr<Action> climbVantagePoint = MakeAction("ClimbVantagePoint", 4);
	ActionAddPrecondition(*climbVantagePoint, "kAtLocation", true);
	ActionAddPrecondition(*climbVantagePoint, "kStamina", true);
	ActionAddEffect(*climbVantagePoint, "kHasHighGround", true);
	ActionAddEffect(*climbVantagePoint, "kAccuracyIncreased", true);

	// Weapon handling actions
	std::unique_ptr<Action> switchToSidearm = MakeAction("SwitchToSidearm", 1);
	ActionAddEffect(*switchToSidearm, "kWeaponArmed", true);
	ActionAddEffect(*switchToSidearm, "kUsingPistol", true);

	std::unique_ptr<Action> switchToRifle = MakeAction("SwitchToRifle", 2);
	ActionAddPrecondition(*switchToRifle, "kHasRifle", true);
	ActionAddEffect(*switchToRifle, "kWeaponArmed", true);
	ActionAddEffect(*switchToRifle, "kUsingRifle", true);

	std::unique_ptr<Action> switchToSniper = MakeAction("SwitchToSniper", 2);
	ActionAddPrecondition(*switchToSniper, "kHasSniper", true);
	ActionAddEffect(*switchToSniper, "kWeaponArmed", true);
	ActionAddEffect(*switchToSniper, "kUsingSniper", true);

	std::unique_ptr<Action> reloadPistol = MakeAction("ReloadPistol", 2);
	ActionAddPrecondition(*reloadPistol, "kUsingPistol", true);
	ActionAddPrecondition(*reloadPistol, "kHasPistolAmmo", true);
	ActionAddEffect(*reloadPistol, "kWeaponLoaded", true);

	std::unique_ptr<Action> reloadRifle = MakeAction("ReloadRifle", 3);
	ActionAddPrecondition(*reloadRifle, "kUsingRifle", true);
	ActionAddPrecondition(*reloadRifle, "kHasRifleAmmo", true);
	ActionAddEffect(*reloadRifle, "kWeaponLoaded", true);

	std::unique_ptr<Action> reloadSniper = MakeAction("ReloadSniper", 4);
	ActionAddPrecondition(*reloadSniper, "kUsingSniper", true);
	ActionAddPrecondition(*reloadSniper, "kHasSniperAmmo", true);
	ActionAddEffect(*reloadSniper, "kWeaponLoaded", true);

	// Combat actions
	std::unique_ptr<Action> quickShot = MakeAction("QuickShot", 3);
	ActionAddPrecondition(*quickShot, "kWeaponArmed", true);
	ActionAddPrecondition(*quickShot, "kWeaponLoaded", true);
	ActionAddEffect(*quickShot, "kTargetIsDead", true);
	ActionAddEffect(*quickShot, "kWeaponLoaded", false);

	std::unique_ptr<Action> aimedShot = MakeAction("AimedShot", 5);
	ActionAddPrecondition(*aimedShot, "kWeaponArmed", true);
	ActionAddPrecondition(*aimedShot, "kWeaponLoaded", true);
	ActionAddPrecondition(*aimedShot, "kAccuracyIncreased", true);
	ActionAddEffect(*aimedShot, "kTargetIsDead", true);
	ActionAddEffect(*aimedShot, "kWeaponLoaded", false);

	std::unique_ptr<Action> sniperShot = MakeAction("SniperShot", 6);
	ActionAddPrecondition(*sniperShot, "kUsingSniper", true);
	ActionAddPrecondition(*sniperShot, "kWeaponLoaded", true);
	ActionAddPrecondition(*sniperShot, "kHasHighGround", true);
	ActionAddEffect(*sniperShot, "kTargetIsDead", true);
	ActionAddEffect(*sniperShot, "kWeaponLoaded", false);

	// Equipment actions
	std::unique_ptr<Action> searchForAmmo = MakeAction("SearchForAmmo", 4);
	ActionAddEffect(*searchForAmmo, "kHasPistolAmmo", true);
	ActionAddEffect(*searchForAmmo, "kHasRifleAmmo", true);

	std::unique_ptr<Action> findRifle = MakeAction("FindRifle", 3);
	ActionAddEffect(*findRifle, "kHasRifle", true);

	std::unique_ptr<Action> findSniper = MakeAction("FindSniper", 5);
	ActionAddEffect(*findSniper, "kHasSniper", true);

	std::unique_ptr<Action> useStim = MakeAction("UseStim", 2);
	ActionAddEffect(*useStim, "kStamina", true);

	// Vehicle actions
	std::unique_ptr<Action> enterVehicle = MakeAction("EnterVehicle", 2);
	ActionAddPrecondition(*enterVehicle, "kAtLocation", true);
	ActionAddEffect(*enterVehicle, "kInVehicle", true);
	ActionAddEffect(*enterVehicle, "kHasCover", true);

	std::unique_ptr<Action> startVehicle = MakeAction("StartVehicle", 1);
	ActionAddPrecondition(*startVehicle, "kInVehicle", true);
	ActionAddEffect(*startVehicle, "kVehicleRunning", true);

	std::unique_ptr<Action> driveVehicle = MakeAction("DriveVehicle", 3);
	ActionAddPrecondition(*driveVehicle, "kInVehicle", true);
	ActionAddPrecondition(*driveVehicle, "kVehicleRunning", true);
	ActionAddEffect(*driveVehicle, "kAtLocation", true);

	// Support actions
	std::unique_ptr<Action> callSupport = MakeAction("CallSupport", 4);
	ActionAddPrecondition(*callSupport, "kHasRadio", true);
	ActionAddEffect(*callSupport, "kSupportAvailable", true);

	std::unique_ptr<Action> markTarget = MakeAction("MarkTarget", 2);
	ActionAddPrecondition(*markTarget, "kHasHighGround", true);
	ActionAddEffect(*markTarget, "kTargetMarked", true);

	std::unique_ptr<Action> callAirstrike = MakeAction("CallAirstrike", 8);
	ActionAddPrecondition(*callAirstrike, "kSupportAvailable", true);
	ActionAddPrecondition(*callAirstrike, "kTargetMarked", true);
	ActionAddEffect(*callAirstrike, "kTargetIsDead", true);

	// Put all actions in the vector
	std::vector<std::unique_ptr<Action>> actions = {
		std::move(sprint),
		std::move(walk),
		std::move(crouch),
		std::move(prone),
		std::move(findCover),
		std::move(enterBuilding),
		std::move(climbVantagePoint),
		std::move(switchToSidearm),
		std::move(switchToRifle),
		std::move(switchToSniper),
		std::move(reloadPistol),
		std::move(reloadRifle),
		std::move(reloadSniper),
		std::move(quickShot),
		std::move(aimedShot),
		std::move(sniperShot),
		std::move(searchForAmmo),
		std::move(findRifle),
		std::move(findSniper),
		std::move(useStim),
		std::move(enterVehicle),
		std::move(startVehicle),
		std::move(driveVehicle),
		std::move(callSupport),
		std::move(markTarget),
		std::move(callAirstrike),
		// me
		std::move(attackFromCover),
		std::move(attack),
		std::move(attackFromVehicle),
		std::move(goTo),
		std::move(useObject),
		std::move(equipWeapon),
		std::move(reloadWeapon)
	};

	WorldState currentState;
	currentState.db["kTargetIsDead"] = false;
	currentState.db["kWeaponArmed"] = false;
	currentState.db["kWeaponLoaded"] = false;
	currentState.db["kAtLocation"] = false;
	currentState.db["kStamina"] = true;
	currentState.db["kHasRadio"] = true;
	currentState.db["kHasPistolAmmo"] = true;
	currentState.db["kHasRifleAmmo"] = false;
	currentState.db["kHasSniperAmmo"] = false;
	currentState.db["kHasRifle"] = false;
	currentState.db["kHasSniper"] = false;
	currentState.db["kAccuracyIncreased"] = false;
	currentState.db["kHasHighGround"] = false;
	currentState.db["kHasCover"] = false;
	currentState.db["kIsStealthy"] = false;

	WorldStatePrint(currentState);

	std::vector<int> plan = Plan(*killEnemy, currentState, actions);

	// Print plan
	std::cout << "Plan found (" << plan.size() << " steps):\n";
	for (const int& actionIndex : plan)
	{
		std::cout << " -> " << actions[actionIndex]->name << " (cost: " << actions[actionIndex]->cost << ")";
		ActionApplyEffect(*actions[actionIndex], currentState);
	}
	std::cout << "\n";

	WorldStatePrint(currentState);

	// Run scalability tests
	GOAPBenchmark::runScalabilityTest(actions);

	// Run correctness tests
	// GOAPBenchmark::runCorrectnessTests();

	return 0;
}
