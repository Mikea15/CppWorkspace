#include "raylib.h"
#include <vector>
#include <random>
#include <algorithm>
#include <cmath>

// PID Controller class
class PIDController {
public:
    float kp, ki, kd = 0.0f;
    float integral = 0.0f;
    float prevError = 0.0f;

    PIDController() = default;
    PIDController(float p, float i, float d) : kp(p), ki(i), kd(d), integral(0), prevError(0) {}

    float calculate(float setpoint, float current, float dt) {
        float error = setpoint - current;
        integral += error * dt;
        float derivative = (error - prevError) / dt;
        prevError = error;

        return kp * error + ki * integral + kd * derivative;
    }

    void reset() {
        integral = 0.0f;
        prevError = 0.0f;
    }
};

// Individual in genetic algorithm
struct Individual {
    float kp, ki, kd = 0.0f;
    float fitness = 0.0f;

    Individual(float p = 0, float i = 0, float d = 0) : kp(p), ki(i), kd(d), fitness(0) {}
};

class GeneticOptimizer {
private:
    std::vector<Individual> population;
    std::mt19937 rng;
    const int populationSize = 50;
    const float mutationRate = 0.2f;
    const float crossoverRate = 0.6f;

public:
    GeneticOptimizer() : rng(std::random_device{}()) {
        // Initialize population with random values
        for (int i = 0; i < populationSize; i++) {
            population.push_back(Individual(
                GetRandomFloat(0, 2),  // kp range
                GetRandomFloat(0, 0.5), // ki range
                GetRandomFloat(0, 1)    // kd range
            ));
        }
    }

    float GetRandomFloat(float min, float max) {
        std::uniform_real_distribution<float> dist(min, max);
        return dist(rng);
    }

    Individual getBest() {
        return *std::max_element(population.begin(), population.end(),
            [](const Individual& a, const Individual& b) { return a.fitness < b.fitness; });
    }

    void evolve() {
        // Sort by fitness
        std::sort(population.begin(), population.end(),
            [](const Individual& a, const Individual& b) { return a.fitness > b.fitness; });

        std::vector<Individual> newPopulation;

        // Elitism: keep best 2 individuals
        newPopulation.push_back(population[0]);
        newPopulation.push_back(population[1]);

        // Create new individuals through crossover and mutation
        while (newPopulation.size() < populationSize) {
            Individual parent1 = selectParent();
            Individual parent2 = selectParent();

            if (GetRandomFloat(0, 1) < crossoverRate) {
                Individual child = crossover(parent1, parent2);
                mutate(child);
                newPopulation.push_back(child);
            }
            else {
                newPopulation.push_back(parent1);
            }
        }

        population = newPopulation;
    }

    Individual selectParent() {
        // Tournament selection
        int idx1 = rand() % populationSize;
        int idx2 = rand() % populationSize;
        return population[idx1].fitness > population[idx2].fitness ? population[idx1] : population[idx2];
    }

    Individual crossover(const Individual& p1, const Individual& p2) {
        return Individual(
            GetRandomFloat(0, 1) < 0.5f ? p1.kp : p2.kp,
            GetRandomFloat(0, 1) < 0.5f ? p1.ki : p2.ki,
            GetRandomFloat(0, 1) < 0.5f ? p1.kd : p2.kd
        );
    }

    void mutate(Individual& ind) {
        if (GetRandomFloat(0, 1) < mutationRate) ind.kp += GetRandomFloat(-0.2f, 0.2f);
        if (GetRandomFloat(0, 1) < mutationRate) ind.ki += GetRandomFloat(-0.05f, 0.05f);
        if (GetRandomFloat(0, 1) < mutationRate) ind.kd += GetRandomFloat(-0.1f, 0.1f);

        // Ensure parameters stay positive
        ind.kp = std::max(0.0f, ind.kp);
        ind.ki = std::max(0.0f, ind.ki);
        ind.kd = std::max(0.0f, ind.kd);
    }

    void evaluatePopulation(float mouseX, float mouseY, float circleX, float circleY) {
        for (auto& ind : population) {
            PIDController pidX(ind.kp, ind.ki, ind.kd);
            PIDController pidY(ind.kp, ind.ki, ind.kd);

            float totalError = 0;
            float simX = circleX;
            float simY = circleY;

            // Simulate PID control for several steps
            for (int i = 0; i < 60; i++) {
                float dtX = pidX.calculate(mouseX, simX, 1.0f / 60.0f);
                float dtY = pidY.calculate(mouseY, simY, 1.0f / 60.0f);

                simX += dtX;
                simY += dtY;

                totalError += std::sqrt(std::pow(mouseX - simX, 2) + std::pow(mouseY - simY, 2));
            }

            ind.fitness = 1.0f / (1.0f + totalError);  // Higher fitness for lower error
        }
    }
};

int main() {
    const int screenWidth = 1240;
    const int screenHeight = 920;

    InitWindow(screenWidth, screenHeight, "Genetic Algorithm PID Optimization");
    // SetTargetFPS(240);

    Vector2 circlePos = { screenWidth / 2.0f, screenHeight / 2.0f };
    GeneticOptimizer optimizer;
    PIDController currentPID;
    Individual bestParams;
    int generation = 0;
    float evaluationTimer = 0;
    const float evaluationInterval = 0.001f;  // Evaluate every 2 seconds

    while (!WindowShouldClose()) {
        Vector2 mousePos = GetMousePosition();

        // Update PID parameters periodically
        const float dt = GetFrameTime();
        evaluationTimer += dt;
        if (evaluationTimer >= evaluationInterval) {
            optimizer.evaluatePopulation(mousePos.x, mousePos.y, circlePos.x, circlePos.y);
            optimizer.evolve();
            bestParams = optimizer.getBest();

            currentPID = PIDController(bestParams.kp, bestParams.ki, bestParams.kd);

            generation++;
            evaluationTimer = 0;
        }

        // Update circle position using PID
        float dtX = currentPID.calculate(mousePos.x, circlePos.x, dt);
        float dtY = currentPID.calculate(mousePos.y, circlePos.y, dt);

        circlePos.x += dtX;
        circlePos.y += dtY;
        

        BeginDrawing();
        ClearBackground(RAYWHITE);

        // Draw circle and mouse cursor
        DrawCircleV(circlePos, 20, RED);
        DrawCircleV(mousePos, 5, BLUE);

        // Draw current parameters
        DrawText(TextFormat("FPS: %d", GetFPS()), 10, 10, 20, BLACK);
        DrawText(TextFormat("Generation: %d", generation), 10, 40, 20, BLACK);
        DrawText(TextFormat("Best Parameters:"), 10, 70, 20, BLACK);
        DrawText(TextFormat("Kp: %.3f", bestParams.kp), 10, 100, 20, BLACK);
        DrawText(TextFormat("Ki: %.3f", bestParams.ki), 10, 130, 20, BLACK);
        DrawText(TextFormat("Kd: %.3f", bestParams.kd), 10, 160, 20, BLACK);

        EndDrawing();
    }

    CloseWindow();
    return 0;
}