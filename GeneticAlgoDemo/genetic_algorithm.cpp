#include "raylib.h"
#include <stdlib.h>
#include <math.h>
#include <time.h>

#define MAX_HUMANS 50
#define MAX_ZOMBIES 30
#define POPULATION_SIZE 50
#define MUTATION_RATE 0.1
#define RESOURCE_COUNT 10

// Add training speed controls
#define MAX_TRAINING_SPEED 50
#define TRAINING_ITERATIONS_PER_FRAME 10

typedef enum {
	PAUSED,
	NORMAL,
	FAST,
	ULTRA_FAST
} SimulationSpeed;

// Add structure to store best genes
typedef struct {
	float speedGene;
	float fearThreshold;
	float resourceAttraction;
	float baseAttraction;
} GeneticProfile;

typedef struct {
	Vector2 position;
	Vector2 velocity;
	float speed;
	float rotation;
	bool alive;
	float lifetime;
	// Genetic traits
	float speedGene;
	float fearThreshold;
	float resourceAttraction;
	float baseAttraction;
	float fitness;
} Human;

typedef struct {
	Vector2 position;
	Vector2 velocity;
	float speed;
	float lifetime;
	bool active;
} Zombie;

typedef struct {
	Vector2 position;
	bool collected;
} Resource;

typedef struct {
	Vector2 position;
	float radius;
} Base;


// Global state
Human humans[MAX_HUMANS];
Zombie zombies[MAX_ZOMBIES];
Resource resources[RESOURCE_COUNT];
Base base = { 0 };
int generation = 1;
float bestFitness = 0;
float avgFitness = 0;
bool trainingMode = true;
GeneticProfile bestGenes = { 0 };
Rectangle toggleButton = { 0 };
Rectangle speedButton = { 0 };
SimulationSpeed currentSpeed = NORMAL;
bool showVisuals = true;

// Function to get current simulation timestep
float getTimeStep() {
	switch (currentSpeed) {
	case PAUSED:
		return 0.0f;
	case NORMAL:
		return GetFrameTime();
	case FAST:
		return GetFrameTime() * 5.0f;
	case ULTRA_FAST:
		return GetFrameTime() * 10.0f;
	default:
		return GetFrameTime();
	}
}

// Function to get number of updates per frame
int getUpdatesPerFrame() {
	switch (currentSpeed) {
	case PAUSED:
		return 0;
	case NORMAL:
		return 1;
	case FAST:
		return 5;
	case ULTRA_FAST:
		return TRAINING_ITERATIONS_PER_FRAME;
	default:
		return 1;
	}
}

const char* getSpeedText() {
	switch (currentSpeed) {
	case PAUSED:
		return "Speed: PAUSED";
	case NORMAL:
		return "Speed: 1x";
	case FAST:
		return "Speed: 5x";
	case ULTRA_FAST:
		return "Speed: MAX";
	default:
		return "Speed: 1x";
	}
}


float clamp(float v, float min, float max) {
	if (v < min) return min;
	if (v > max) return max;
	return v;
}

// Initialize a human with specific genes
void initHumanWithGenes(Human* human, GeneticProfile genes) {
	human->position = { (float)GetRandomValue(0, GetScreenWidth()), (float)GetRandomValue(0, GetScreenHeight()) };
	human->velocity = { 0, 0 };
	human->alive = true;
	human->lifetime = 0;

	human->speedGene = genes.speedGene;
	human->fearThreshold = genes.fearThreshold;
	human->resourceAttraction = genes.resourceAttraction;
	human->baseAttraction = genes.baseAttraction;
	human->fitness = 0;
}

// Initialize a human with random genes
void initHuman(Human* human) {
	if (!trainingMode && bestGenes.speedGene != 0) {
		// Use best genes in simulation mode
		initHumanWithGenes(human, bestGenes);
	}
	else {
		// Random initialization for training
		human->position = { (float)GetRandomValue(0, GetScreenWidth()), (float)GetRandomValue(0, GetScreenHeight()) };
		human->velocity = { 0, 0 };
		human->alive = true;
		human->lifetime = 0;

		human->speedGene = GetRandomValue(50, 150) / 100.0f;
		human->fearThreshold = GetRandomValue(50, 200);
		human->resourceAttraction = GetRandomValue(50, 150) / 100.0f;
		human->baseAttraction = GetRandomValue(50, 150) / 100.0f;
		human->fitness = 0;
	}
}


// Initialize a zombie
void initZombie(Zombie* zombie) {
	zombie->position = { (float)GetRandomValue(0, GetScreenWidth()), (float)GetRandomValue(0, GetScreenHeight()) };
	zombie->velocity = { 0, 0 };
	zombie->speed = 2.0f;
	zombie->lifetime = 0;
	zombie->active = true;
}

// Initialize resources
void initResources() {
	for (int i = 0; i < RESOURCE_COUNT; i++) {
		resources[i].position = { (float)GetRandomValue(0, GetScreenWidth()), (float)GetRandomValue(0, GetScreenHeight()) };
		resources[i].collected = false;
	}
}

// Calculate distance between two points
float getDistance(Vector2 a, Vector2 b) {
	return sqrt(pow(b.x - a.x, 2) + pow(b.y - a.y, 2));
}

// Update human behavior based on genes
void updateHuman(Human* human, float deltaTime) {
	if (!human->alive) return;

	Vector2 acceleration = { 0, 0 };
	float closestZombieDist = INFINITY;
	Vector2 closestZombieDir = { 0, 0 };

	// Check for nearby zombies
	for (int i = 0; i < MAX_ZOMBIES; i++) {
		if (!zombies[i].active) continue;

		float dist = getDistance(human->position, zombies[i].position);
		if (dist < closestZombieDist) {
			closestZombieDist = dist;
			closestZombieDir = {
				zombies[i].position.x - human->position.x,
				zombies[i].position.y - human->position.y
			};
		}
	}

	// Flee from zombies if they're too close
	if (closestZombieDist < human->fearThreshold) {
		float magnitude = sqrt(closestZombieDir.x * closestZombieDir.x + closestZombieDir.y * closestZombieDir.y);
		if (magnitude > 0) {
			acceleration.x -= (closestZombieDir.x / magnitude) * 2.0f;
			acceleration.y -= (closestZombieDir.y / magnitude) * 2.0f;
		}
	}

	// Look for nearest resource
	float closestResourceDist = INFINITY;
	Vector2 closestResourceDir = { 0, 0 };
	for (int i = 0; i < RESOURCE_COUNT; i++) {
		if (resources[i].collected) continue;

		float dist = getDistance(human->position, resources[i].position);
		if (dist < closestResourceDist) {
			closestResourceDist = dist;
			closestResourceDir = {
				resources[i].position.x - human->position.x,
				resources[i].position.y - human->position.y
			};
		}
	}

	// Move towards resources with gene-based attraction
	if (closestResourceDist < INFINITY) {
		float magnitude = sqrt(closestResourceDir.x * closestResourceDir.x + closestResourceDir.y * closestResourceDir.y);
		if (magnitude > 0) {
			acceleration.x += (closestResourceDir.x / magnitude) * human->resourceAttraction;
			acceleration.y += (closestResourceDir.y / magnitude) * human->resourceAttraction;
		}
	}

	// Apply movement
	human->velocity.x += acceleration.x * deltaTime;
	human->velocity.y += acceleration.y * deltaTime;

	// Apply speed gene
	float speed = human->speedGene * 100.0f;
	float velocityMagnitude = sqrt(human->velocity.x * human->velocity.x + human->velocity.y * human->velocity.y);
	if (velocityMagnitude > speed) {
		human->velocity.x = (human->velocity.x / velocityMagnitude) * speed;
		human->velocity.y = (human->velocity.y / velocityMagnitude) * speed;
	}

	// Update position
	human->position.x += human->velocity.x * deltaTime;
	human->position.y += human->velocity.y * deltaTime;

	// Keep in bounds
	human->position.x = clamp(human->position.x, 0, GetScreenWidth());
	human->position.y = clamp(human->position.y, 0, GetScreenHeight());

	// Update lifetime and fitness
	human->lifetime += deltaTime;
	human->fitness = human->lifetime;
}

void updateZombie(Zombie* zombie, float deltaTime) {
	if (!zombie->active) return;

	// Find closest human
	float closestDist = INFINITY;
	Vector2 targetDir = { 0, 0 };

	for (int i = 0; i < MAX_HUMANS; i++) {
		if (!humans[i].alive) continue;

		float dist = getDistance(zombie->position, humans[i].position);
		if (dist < closestDist) {
			closestDist = dist;
			targetDir = {
				humans[i].position.x - zombie->position.x,
				humans[i].position.y - zombie->position.y
			};
		}
	}

	// Move towards closest human
	if (closestDist < INFINITY) {
		float magnitude = sqrt(targetDir.x * targetDir.x + targetDir.y * targetDir.y);
		if (magnitude > 0) {
			zombie->velocity.x = (targetDir.x / magnitude) * zombie->speed;
			zombie->velocity.y = (targetDir.y / magnitude) * zombie->speed;
		}
	}

	// Update position
	zombie->position.x += zombie->velocity.x * deltaTime;
	zombie->position.y += zombie->velocity.y * deltaTime;

	// Check for collisions with humans
	for (int i = 0; i < MAX_HUMANS; i++) {
		if (!humans[i].alive) continue;

		if (getDistance(zombie->position, humans[i].position) < 10.0f) {
			humans[i].alive = false;
		}
	}

	// Update lifetime
	zombie->lifetime += deltaTime;
	if (zombie->lifetime > 60.0f) { // Die after 60 seconds
		zombie->active = false;
	}
}

// Genetic algorithm functions
void crossover(Human* parent1, Human* parent2, Human* child) {
	// Randomly choose genes from parents
	child->speedGene = GetRandomValue(0, 1) ? parent1->speedGene : parent2->speedGene;
	child->fearThreshold = GetRandomValue(0, 1) ? parent1->fearThreshold : parent2->fearThreshold;
	child->resourceAttraction = GetRandomValue(0, 1) ? parent1->resourceAttraction : parent2->resourceAttraction;
	child->baseAttraction = GetRandomValue(0, 1) ? parent1->baseAttraction : parent2->baseAttraction;
}

void mutate(Human* human) {
	if (GetRandomValue(0, 100) < MUTATION_RATE * 100) {
		human->speedGene += GetRandomValue(-20, 20) / 100.0f;
	}
	if (GetRandomValue(0, 100) < MUTATION_RATE * 100) {
		human->fearThreshold += GetRandomValue(-20, 20);
	}
	if (GetRandomValue(0, 100) < MUTATION_RATE * 100) {
		human->resourceAttraction += GetRandomValue(-20, 20) / 100.0f;
	}
	if (GetRandomValue(0, 100) < MUTATION_RATE * 100) {
		human->baseAttraction += GetRandomValue(-20, 20) / 100.0f;
	}
}

void evolvePopulation() {
	if (!trainingMode) return;  // Only evolve in training mode

	// Sort humans by fitness
	for (int i = 0; i < MAX_HUMANS; i++) {
		for (int j = i + 1; j < MAX_HUMANS; j++) {
			if (humans[j].fitness > humans[i].fitness) {
				Human temp = humans[i];
				humans[i] = humans[j];
				humans[j] = temp;
			}
		}
	}

	// Update best genes if we found better ones
	if (humans[0].fitness > bestFitness) {
		bestFitness = humans[0].fitness;
		bestGenes.speedGene = humans[0].speedGene;
		bestGenes.fearThreshold = humans[0].fearThreshold;
		bestGenes.resourceAttraction = humans[0].resourceAttraction;
		bestGenes.baseAttraction = humans[0].baseAttraction;
	}

	// Calculate average fitness
	float totalFitness = 0;
	for (int i = 0; i < MAX_HUMANS; i++) {
		totalFitness += humans[i].fitness;
	}
	avgFitness = totalFitness / MAX_HUMANS;

	// Create new generation
	Human newGeneration[MAX_HUMANS];

	// Keep best performers
	for (int i = 0; i < MAX_HUMANS / 4; i++) {
		newGeneration[i] = humans[i];
		initHuman(&newGeneration[i]);
	}

	// Create offspring
	for (int i = MAX_HUMANS / 4; i < MAX_HUMANS; i++) {
		int parent1 = GetRandomValue(0, MAX_HUMANS / 2);
		int parent2 = GetRandomValue(0, MAX_HUMANS / 2);

		crossover(&humans[parent1], &humans[parent2], &newGeneration[i]);
		mutate(&newGeneration[i]);
		initHuman(&newGeneration[i]);
	}

	// Replace old generation
	for (int i = 0; i < MAX_HUMANS; i++) {
		humans[i] = newGeneration[i];
	}

	generation++;
}

void resetSimulation() {
	// Reset all entities
	for (int i = 0; i < MAX_HUMANS; i++) {
		initHuman(&humans[i]);
	}

	for (int i = 0; i < MAX_ZOMBIES; i++) {
		initZombie(&zombies[i]);
	}

	initResources();

	if (!trainingMode) {
		// In simulation mode, don't increment generation
		generation = generation;
	}
}


// Quick simulation without graphics for ultra-fast training
void runQuickSimulation() {
	float simulationTime = 0;
	float timeStep = 1.0f / 60.0f; // Fixed timestep for consistency

	while (simulationTime < 10.0f) { // Run for 10 seconds simulation time
		// Update humans and zombies
		for (int i = 0; i < MAX_HUMANS; i++) {
			if (humans[i].alive) {
				updateHuman(&humans[i], timeStep);
			}
		}

		for (int i = 0; i < MAX_ZOMBIES; i++) {
			if (zombies[i].active) {
				updateZombie(&zombies[i], timeStep);
			}
		}

		simulationTime += timeStep;
	}
}

// Modified main function
int main(void) {
	const int screenWidth = 800;
	const int screenHeight = 600;

	InitWindow(screenWidth, screenHeight, "Genetic Algorithm Survival Game");
	SetTargetFPS(60);

	// Initialize buttons
	toggleButton = { 10, screenHeight - 40, 200, 30 };
	speedButton = { 220, screenHeight - 40, 200, 30 };

	// Initialize game state
	resetSimulation();
	base.position = { screenWidth / 2.0f, screenHeight / 2.0f };
	base.radius = 30.0f;

	while (!WindowShouldClose()) {
		// Handle toggle button
		Vector2 mousePoint = GetMousePosition();
		if (CheckCollisionPointRec(mousePoint, toggleButton) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
			trainingMode = !trainingMode;
			resetSimulation();
		}

		// Handle speed button
		if (CheckCollisionPointRec(mousePoint, speedButton) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
			currentSpeed = (SimulationSpeed)(((int)currentSpeed + 1) % 4);  // Cycle through speeds
			showVisuals = currentSpeed != ULTRA_FAST;
		}

		// Handle keyboard shortcuts
		if (IsKeyPressed(KEY_SPACE)) {
			currentSpeed = (currentSpeed == PAUSED) ? NORMAL : PAUSED;
		}
		if (IsKeyPressed(KEY_ONE)) currentSpeed = NORMAL;
		if (IsKeyPressed(KEY_TWO)) currentSpeed = FAST;
		if (IsKeyPressed(KEY_THREE)) currentSpeed = ULTRA_FAST;

		// Update simulation
		int updates = getUpdatesPerFrame();
		float timeStep = getTimeStep();

		for (int update = 0; update < updates; update++) {
			if (currentSpeed == ULTRA_FAST && trainingMode) {
				runQuickSimulation();
			}
			else {
				// Normal update loop
				for (int i = 0; i < MAX_HUMANS; i++) {
					updateHuman(&humans[i], timeStep);
				}

				for (int i = 0; i < MAX_ZOMBIES; i++) {
					updateZombie(&zombies[i], timeStep);
				}
			}

			// Check if simulation needs reset
			bool allDead = true;
			for (int i = 0; i < MAX_HUMANS; i++) {
				if (humans[i].alive) {
					allDead = false;
					break;
				}
			}

			bool noZombies = true;
			for (int i = 0; i < MAX_ZOMBIES; i++) {
				if (zombies[i].active) {
					noZombies = false;
					break;
				}
			}



			if (allDead || noZombies) {
				evolvePopulation();
				resetSimulation();
			}
		}

		// Drawing
		if (showVisuals) {
			BeginDrawing();
			ClearBackground(RAYWHITE);

			// Draw game elements
			DrawCircleV(base.position, base.radius, DARKGRAY);

			for (int i = 0; i < RESOURCE_COUNT; i++) {
				if (!resources[i].collected) {
					DrawCircleV(resources[i].position, 5, GREEN);
				}
			}

			for (int i = 0; i < MAX_HUMANS; i++) {
				if (humans[i].alive) {
					DrawCircleV(humans[i].position, 10, BLUE);
				}
			}

			for (int i = 0; i < MAX_ZOMBIES; i++) {
				if (zombies[i].active) {
					DrawCircleV(zombies[i].position, 10, RED);
				}
			}

			// Draw UI elements
			DrawRectangleRec(toggleButton, LIGHTGRAY);
			DrawRectangleLinesEx(toggleButton, 1, BLACK);
			DrawText(trainingMode ? "Mode: Training" : "Mode: Simulation",
				toggleButton.x + 10, toggleButton.y + 5, 20, BLACK);

			DrawRectangleRec(speedButton, LIGHTGRAY);
			DrawRectangleLinesEx(speedButton, 1, BLACK);
			DrawText(getSpeedText(), speedButton.x + 10, speedButton.y + 5, 20, BLACK);

			// Draw stats
			DrawText(TextFormat("Generation: %d", generation), 10, 10, 20, BLACK);
			DrawText(TextFormat("Best Fitness: %.2f", bestFitness), 10, 35, 20, BLACK);
			DrawText(TextFormat("Avg Fitness: %.2f", avgFitness), 10, 60, 20, BLACK);

			if (!trainingMode) {
				DrawText("Best Genes:", 10, 85, 20, BLACK);
				DrawText(TextFormat("Speed: %.2f", bestGenes.speedGene), 10, 110, 20, BLACK);
				DrawText(TextFormat("Fear: %.2f", bestGenes.fearThreshold), 10, 135, 20, BLACK);
				DrawText(TextFormat("Resource: %.2f", bestGenes.resourceAttraction), 10, 160, 20, BLACK);
				DrawText(TextFormat("Base: %.2f", bestGenes.baseAttraction), 10, 185, 20, BLACK);
			}

			// Draw controls help
			DrawText("Controls: SPACE=Pause, 1=Normal, 2=Fast, 3=Ultra",
				10, screenHeight - 70, 20, DARKGRAY);

			EndDrawing();
		}
	}

	CloseWindow();
	return 0;
}
