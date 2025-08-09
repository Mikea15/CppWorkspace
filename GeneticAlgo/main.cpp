#include "raylib.h"
#include <vector>
#include <random>
#include <algorithm>
#include <cmath>
#include <iostream>

// Constants
const int SCREEN_WIDTH = 800;
const int SCREEN_HEIGHT = 600;
const int POPULATION_SIZE = 50;
const float MUTATION_RATE = 0.1f;
const float MUTATION_RANGE = 0.2f;
const int NUM_WEIGHTS = 4;  // Added weight for edge avoidance
const float ENEMY_SIZE = 20.0f;
const float PLAYER_SIZE = 20.0f;
const float OBSTACLE_SIZE = 30.0f;
const float MOVEMENT_SPEED = 3.0f;
const float DANGER_ZONE = 150.0f;
const float EDGE_THRESHOLD = 50.0f;  // Distance from edge to start considering wrapping

// Training configuration
const int FAST_TRAIN_GENERATIONS = 100;
const int SIMULATED_FRAMES_PER_GENERATION = 1000;
const int DISPLAY_FRAMES_PER_GENERATION = 600;

struct Vector2D {
	float x, y;

	Vector2D operator+(const Vector2D& other) const {
		return { x + other.x, y + other.y };
	}

	Vector2D operator-(const Vector2D& other) const {
		return { x - other.x, y - other.y };
	}

	Vector2D operator*(float scalar) const {
		return { x * scalar, y * scalar };
	}
};

float getDistance(Vector2D a, Vector2D b) {
	// Consider wrapped distances
	float dx = std::abs(a.x - b.x);
	float dy = std::abs(a.y - b.y);

	// Check if wrapped distance is shorter
	if (dx > SCREEN_WIDTH / 2) dx = SCREEN_WIDTH - dx;
	if (dy > SCREEN_HEIGHT / 2) dy = SCREEN_HEIGHT - dy;

	return std::sqrt(dx * dx + dy * dy);
}

class Enemy {
public:
	std::vector<float> weights;
	float fitness;
	Vector2D position;
	Vector2D velocity;
	Color color;
	bool isAlive;

	Enemy() : fitness(0), isAlive(true), velocity({ 0, 0 }) {
		weights.resize(NUM_WEIGHTS);
		position = { 50.0f, 50.0f };
		color = GREEN;
	}

	Vector2D decideMovement(Vector2D playerPos, const std::vector<Vector2D>& obstacles) {
		Vector2D moveDir = { 0, 0 };

		// Avoidance behavior
		Vector2D avoidDir = getAvoidanceVector(playerPos);

		// Wandering behavior
		Vector2D wanderDir = {
			static_cast<float>(sin(GetTime() * weights[1])),
			static_cast<float>(cos(GetTime() * weights[1]))
		};

		// Obstacle avoidance
		Vector2D dodgeDir = getObstacleAvoidance(obstacles);

		// Edge behavior (screen wrapping vs avoidance)
		Vector2D edgeDir = getEdgeBehavior();

		// Combine behaviors using weights
		moveDir.x = weights[0] * avoidDir.x +
			weights[1] * wanderDir.x +
			weights[2] * dodgeDir.x +
			weights[3] * edgeDir.x;
		moveDir.y = weights[0] * avoidDir.y +
			weights[1] * wanderDir.y +
			weights[2] * dodgeDir.y +
			weights[3] * edgeDir.y;

		// Normalize
		float magnitude = std::sqrt(moveDir.x * moveDir.x + moveDir.y * moveDir.y);
		if (magnitude > 0) {
			moveDir.x /= magnitude;
			moveDir.y /= magnitude;
		}

		return moveDir;
	}

	void updatePosition(Vector2D moveDir) {
		// Update velocity with some inertia
		velocity.x = velocity.x * 0.8f + moveDir.x * MOVEMENT_SPEED * 0.2f;
		velocity.y = velocity.y * 0.8f + moveDir.y * MOVEMENT_SPEED * 0.2f;

		// Update position
		position.x += velocity.x;
		position.y += velocity.y;

		// Screen wrapping
		if (position.x < 0) position.x += SCREEN_WIDTH;
		if (position.x >= SCREEN_WIDTH) position.x -= SCREEN_WIDTH;
		if (position.y < 0) position.y += SCREEN_HEIGHT;
		if (position.y >= SCREEN_HEIGHT) position.y -= SCREEN_HEIGHT;
	}

private:
	Vector2D getAvoidanceVector(Vector2D playerPos) {
		Vector2D avoidDir = position - playerPos;
		float dist = getDistance(position, playerPos);

		if (dist > 0) {
			avoidDir.x /= dist;
			avoidDir.y /= dist;

			// Stronger avoidance when closer
			if (dist < DANGER_ZONE) {
				float factor = (DANGER_ZONE - dist) / DANGER_ZONE;
				avoidDir.x *= factor;
				avoidDir.y *= factor;
			}
		}

		return avoidDir;
	}

	Vector2D getObstacleAvoidance(const std::vector<Vector2D>& obstacles) {
		Vector2D dodgeDir = { 0, 0 };
		for (const auto& obstacle : obstacles) {
			float obstDist = getDistance(position, obstacle);
			if (obstDist < OBSTACLE_SIZE * 2) {
				Vector2D awayDir = position - obstacle;
				float scale = 1.0f / (obstDist + 1.0f);
				dodgeDir.x += awayDir.x * scale;
				dodgeDir.y += awayDir.y * scale;
			}
		}
		return dodgeDir;
	}

	Vector2D getEdgeBehavior() {
		Vector2D edgeDir = { 0, 0 };

		// Check horizontal edges
		if (position.x < EDGE_THRESHOLD) {
			edgeDir.x = 1;
		}
		else if (position.x > SCREEN_WIDTH - EDGE_THRESHOLD) {
			edgeDir.x = -1;
		}

		// Check vertical edges
		if (position.y < EDGE_THRESHOLD) {
			edgeDir.y = 1;
		}
		else if (position.y > SCREEN_HEIGHT - EDGE_THRESHOLD) {
			edgeDir.y = -1;
		}

		return edgeDir;
	}
};

class GeneticAlgorithm {
private:
	std::vector<Enemy> population;
	std::random_device rd;
	std::mt19937 gen;

public:
	GeneticAlgorithm() : gen(rd()) {
		population.resize(POPULATION_SIZE);
		initializePopulation();
	}

	void initializePopulation() {
		std::uniform_real_distribution<float> dist(0.0f, 1.0f);

		for (auto& enemy : population) {
			float sum = 0;
			for (int i = 0; i < NUM_WEIGHTS; i++) {
				enemy.weights[i] = dist(gen);
				sum += enemy.weights[i];
			}
			// Normalize weights
			for (int i = 0; i < NUM_WEIGHTS; i++) {
				enemy.weights[i] /= sum;
			}

			// Random starting position
			enemy.position = {
				static_cast<float>(dist(gen) * SCREEN_WIDTH),
				static_cast<float>(dist(gen) * SCREEN_HEIGHT)
			};
		}
	}

	Enemy crossover(const Enemy& parent1, const Enemy& parent2) {
		Enemy child;
		std::uniform_real_distribution<float> dist(0.0f, 1.0f);

		float sum = 0;
		for (int i = 0; i < NUM_WEIGHTS; i++) {
			float mix = dist(gen);
			child.weights[i] = mix * parent1.weights[i] + (1 - mix) * parent2.weights[i];
			sum += child.weights[i];
		}

		// Normalize weights
		for (int i = 0; i < NUM_WEIGHTS; i++) {
			child.weights[i] /= sum;
		}

		return child;
	}

	void mutate(Enemy& enemy) {
		std::uniform_real_distribution<float> dist(0.0f, 1.0f);
		std::uniform_real_distribution<float> mutation(-MUTATION_RANGE, MUTATION_RANGE);

		if (dist(gen) < MUTATION_RATE) {
			int index = static_cast<int>(dist(gen) * NUM_WEIGHTS);
			enemy.weights[index] += mutation(gen);

			// Ensure positive weights and normalize
			float sum = 0;
			for (int i = 0; i < NUM_WEIGHTS; i++) {
				enemy.weights[i] = std::max(0.0f, enemy.weights[i]);
				sum += enemy.weights[i];
			}
			for (int i = 0; i < NUM_WEIGHTS; i++) {
				enemy.weights[i] /= sum;
			}
		}
	}

	void evolve() {
		std::vector<Enemy> newPopulation;
		std::uniform_int_distribution<int> dist(0, POPULATION_SIZE - 1);

		// Tournament selection and evolution
		while (newPopulation.size() < POPULATION_SIZE) {
			// Select parents through tournament
			Enemy parent1 = selectParent();
			Enemy parent2 = selectParent();

			// Create child
			Enemy child = crossover(parent1, parent2);
			mutate(child);

			// Inherit random parent position
			child.position = (dist(gen) % 2 == 0) ? parent1.position : parent2.position;

			newPopulation.push_back(child);
		}

		population = newPopulation;
	}

	Enemy selectParent() {
		std::uniform_int_distribution<int> dist(0, POPULATION_SIZE - 1);
		const int TOURNAMENT_SIZE = 5;

		Enemy best = population[dist(gen)];
		for (int i = 1; i < TOURNAMENT_SIZE; i++) {
			Enemy contestant = population[dist(gen)];
			if (contestant.fitness > best.fitness) {
				best = contestant;
			}
		}
		return best;
	}

	std::vector<Enemy>& getPopulation() {
		return population;
	}


	void fastTrain(const std::vector<Vector2D>& obstacles) {
		std::cout << "Fast training in progress...\n";

		// Create simulated player movement pattern
		std::vector<Vector2D> simulatedPlayerPath;
		for (int i = 0; i < SIMULATED_FRAMES_PER_GENERATION; i++) {
			float angle = (float)i / 50.0f;
			Vector2D pos = {
				SCREEN_WIDTH / 2 + cos(angle) * 200,
				SCREEN_HEIGHT / 2 + sin(angle) * 200
			};
			simulatedPlayerPath.push_back(pos);
		}

		// Run accelerated evolution
		for (int gen = 0; gen < FAST_TRAIN_GENERATIONS; gen++) {
			// Simulate each enemy
			for (auto& enemy : population) {
				enemy.isAlive = true;
				enemy.fitness = 0;
				enemy.position = {
					static_cast<float>(SCREEN_WIDTH / 2),
					static_cast<float>(SCREEN_HEIGHT / 2)
				};

				float totalDistance = 0;
				bool survived = true;

				// Simulate through all frames
				for (const auto& playerPos : simulatedPlayerPath) {
					if (!survived) break;

					Vector2D moveDir = enemy.decideMovement(playerPos, obstacles);
					enemy.position.x += moveDir.x * MOVEMENT_SPEED;
					enemy.position.y += moveDir.y * MOVEMENT_SPEED;

					// Keep in bounds
					enemy.position.x = std::clamp(enemy.position.x, 0.0f, SCREEN_WIDTH - ENEMY_SIZE);
					enemy.position.y = std::clamp(enemy.position.y, 0.0f, SCREEN_HEIGHT - ENEMY_SIZE);

					// Check survival
					float playerDist = getDistance(enemy.position, playerPos);
					if (playerDist < PLAYER_SIZE + ENEMY_SIZE) {
						survived = false;
					}

					totalDistance += playerDist;

					// Check obstacles
					for (const auto& obstacle : obstacles) {
						float obstDist = getDistance(enemy.position, obstacle);
						if (obstDist < OBSTACLE_SIZE) {
							totalDistance *= 0.5f;
						}
					}
				}

				enemy.fitness = survived ? totalDistance : totalDistance * 0.1f;
			}

			// Evolve to next generation
			evolve();

			if (gen % 10 == 0) {
				std::cout << "Generation " << gen << " completed\n";
			}
		}

		std::cout << "Fast training completed!\n";
	}

	void continuousTraining(Vector2D& playerPos, float& playerDirection) {
		// Simulate player movement
		playerPos.x += playerDirection * MOVEMENT_SPEED * 2;

		// Reverse direction at screen edges
		if (playerPos.x <= 0 || playerPos.x >= SCREEN_WIDTH) {
			playerDirection *= -1;
			playerPos.x = std::clamp(playerPos.x, 0.0f, static_cast<float>(SCREEN_WIDTH));
		}
	}
};

int main() {
	InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Enemy Evolution - Continuous Training");
	SetTargetFPS(60);

	GeneticAlgorithm ga;
	Vector2D playerPos = { SCREEN_WIDTH / 2.0f, SCREEN_HEIGHT / 2.0f };
	float playerDirection = 1.0f;  // Start moving right
	bool useMouseControl = false;

	std::vector<Vector2D> obstacles = {
		{200, 200},
		{600, 400},
		{400, 150},
		{150, 450}
	};

	int generation = 0;
	int frameCount = 0;
	const int FRAMES_PER_GENERATION = 600;
	int survivingEnemies = POPULATION_SIZE;

	while (!WindowShouldClose()) {
		// Toggle between mouse and automated movement
		if (IsKeyPressed(KEY_SPACE)) {
			useMouseControl = !useMouseControl;
		}

		// Update player position
		if (useMouseControl) {
			playerPos = {
				static_cast<float>(GetMouseX()),
				static_cast<float>(GetMouseY())
			};
		}
		else {
			ga.continuousTraining(playerPos, playerDirection);
		}

		// Update enemies
		auto& population = ga.getPopulation();
		survivingEnemies = POPULATION_SIZE;

		for (auto& enemy : population) {
			if (!enemy.isAlive) {
				survivingEnemies--;
				continue;
			}

			Vector2D moveDir = enemy.decideMovement(playerPos, obstacles);
			enemy.updatePosition(moveDir);

			// Calculate fitness
			float playerDist = getDistance(enemy.position, playerPos);

			if (playerDist < PLAYER_SIZE + ENEMY_SIZE) {
				enemy.isAlive = false;
				enemy.color = RED;
				survivingEnemies--;
				continue;
			}

			enemy.fitness = playerDist;

			// Obstacle penalties
			for (const auto& obstacle : obstacles) {
				float obstDist = getDistance(enemy.position, obstacle);
				if (obstDist < OBSTACLE_SIZE) {
					enemy.fitness *= 0.5f;
				}
			}
		}

		// Evolution
		frameCount++;
		if (frameCount >= FRAMES_PER_GENERATION || survivingEnemies == 0) {
			ga.evolve();
			generation++;
			frameCount = 0;

			// Reset enemies
			for (auto& enemy : population) {
				enemy.isAlive = true;
				enemy.color = GREEN;
				enemy.position = {
					static_cast<float>(GetRandomValue(0, SCREEN_WIDTH - ENEMY_SIZE)),
					static_cast<float>(GetRandomValue(0, SCREEN_HEIGHT - ENEMY_SIZE))
				};
				enemy.velocity = { 0, 0 };
			}
		}

		// Drawing
		BeginDrawing();
		ClearBackground(RAYWHITE);

		// Draw obstacles
		for (const auto& obstacle : obstacles) {
			DrawCircle(obstacle.x, obstacle.y, OBSTACLE_SIZE, GRAY);
		}

		// Draw danger zone around player
		DrawCircle(playerPos.x, playerPos.y, DANGER_ZONE, Fade(RED, 0.1f));

		// Draw player
		DrawCircle(playerPos.x, playerPos.y, PLAYER_SIZE, BLUE);

		// Draw enemies
		for (const auto& enemy : population) {
			if (enemy.isAlive) {
				DrawCircle(enemy.position.x, enemy.position.y, ENEMY_SIZE, enemy.color);
			}
			else {
				DrawCircle(enemy.position.x, enemy.position.y, ENEMY_SIZE * 0.7f,
					Fade(enemy.color, 0.5f));
			}
		}

		// Draw UI
		DrawText(TextFormat("Generation: %d", generation), 10, 10, 20, BLACK);
		DrawText(TextFormat("Surviving: %d", survivingEnemies), 10, 40, 20, BLACK);
		DrawText(useMouseControl ? "Mouse Control (SPACE to toggle)" :
			"Auto Training (SPACE to toggle)",
			10, SCREEN_HEIGHT - 30, 20, DARKGRAY);

		EndDrawing();
	}

	CloseWindow();
	return 0;
}