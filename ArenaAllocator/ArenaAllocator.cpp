// ArenaAllocator.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

#include <iostream>
#include <vector>
#include <random>

#include "Bench.h"
#include "ArenaAllocator.h"

int Rand(int min, int max) {
    // Create a random number generator
    static std::mt19937 generator(std::time(nullptr));

    // Create a distribution that excludes the max value
    std::uniform_int_distribution<int> distribution(min, max - 1);

    // Generate and return the random number
    return distribution(generator);
}


void runVectorBenchmarks(size_t vectorSize) {
    // Prepare random number generator for later use
    std::random_device rd;
    std::mt19937 gen(rd());

    // 1. Create Vector
    {
        Bench benchmark("Vector Creation");
        std::vector<int> vec;
        vec.reserve(vectorSize);  // Pre-allocate memory
    }

    // 2. Sequential Assignment
    {
        Bench benchmark("Sequential Assignment");
        std::vector<int> vec(vectorSize);
        for (size_t i = 0; i < vectorSize; ++i) {
            vec[i] = static_cast<int>(i);
        }
    }

    // 3. Sequential Reading
    {
        Bench benchmark("Sequential Reading");
        std::vector<int> vec(vectorSize);
        for (size_t i = 0; i < vectorSize; ++i) {
            vec[i] = static_cast<int>(i);
        }

        volatile int sum = 0;  // Prevent compiler optimization
        for (size_t i = 0; i < vectorSize; ++i) {
            sum += vec[i];
        }
    }

    // 4. Random Reading
    {
        // Create a list of random indices
        Bench benchmark("Random Reading");
        std::vector<int> vec(vectorSize);
        for (size_t i = 0; i < vectorSize; ++i) {
            vec[i] = static_cast<int>(i);
        }

        volatile int sum = 0;  // Prevent compiler optimization
        for (size_t i = 0; i < vectorSize; ++i) {
            int rndIdx = Rand(0, vectorSize - 1);
            sum += vec[rndIdx];
        }
    }


    // 5. Removal (from end and middle)
    {
        Bench benchmark("Vector Removal");
        std::vector<int> vec(vectorSize);
        for (size_t i = 0; i < vectorSize; ++i) {
            vec[i] = static_cast<int>(i);
        }

        // Remove from end
        while (!vec.empty()) {
            vec.pop_back();
        }
    }
}

void runArenaBenchmarks(size_t vectorSize) {
    // Prepare random number generator for later use
    std::random_device rd;
    std::mt19937 gen(rd());

    // 1. Create Vector
    {
        Bench benchmark("Vector Creation");
        Arena* main_arena = ArenaAlloc(vectorSize * sizeof(int));
        ArenaRelease(main_arena);
    }

    // 2. Sequential Assignment
    {
        Bench benchmark("Sequential Assignment");
        Arena* main_arena = ArenaAlloc(vectorSize * sizeof(int));
        int* int_array = PushArray(main_arena, int, vectorSize);
        for (size_t i = 0; i < vectorSize; ++i) {
            int_array[i] = static_cast<int>(i);
        }
        ArenaRelease(main_arena);
    }

    // 3. Sequential Reading
    {
        Bench benchmark("Sequential Reading");
        Arena* main_arena = ArenaAlloc(vectorSize * sizeof(int));
        int* int_array = PushArray(main_arena, int, vectorSize);
        for (size_t i = 0; i < vectorSize; ++i) {
            int_array[i] = static_cast<int>(i);
        }

        volatile int sum = 0;  // Prevent compiler optimization
        for (size_t i = 0; i < vectorSize; ++i) {
            sum += int_array[i];
        }
        ArenaRelease(main_arena);
    }

    // 4. Random Reading
    {
        // Create a list of random indices
        Bench benchmark("Random Reading");
        Arena* main_arena = ArenaAlloc(vectorSize * sizeof(int));
        int* int_array = PushArray(main_arena, int, vectorSize);
        for (size_t i = 0; i < vectorSize; ++i) {
            int_array[i] = static_cast<int>(i);
        }

        volatile int sum = 0;  // Prevent compiler optimization
        for (size_t i = 0; i < vectorSize; ++i) {
            int rndIdx = Rand(0, vectorSize - 1);
            sum += int_array[rndIdx];
        }
    }

    // 5. Removal (from end and middle)
    {
        Bench benchmark("Vector Removal");
        Arena* main_arena = ArenaAlloc(vectorSize * sizeof(int));
        int* int_array = PushArray(main_arena, int, vectorSize);
        for (size_t i = 0; i < vectorSize; ++i) {
            int_array[i] = static_cast<int>(i);
        }

        ArenaClear(main_arena);
        ArenaRelease(main_arena);
    }
}

int main()
{
    // Adjust this size based on your system's capabilities
    const size_t vectorSize = 100'000'000;  // 10 million elements

    std::cout << "Running std::vector benchmarks with " << vectorSize << " elements:" << std::endl;
    runVectorBenchmarks(vectorSize);

    std::cout << "Running Arena benchmarks with " << vectorSize << " elements:" << std::endl;
    runArenaBenchmarks(vectorSize);

	getchar();
	return 0;
}
