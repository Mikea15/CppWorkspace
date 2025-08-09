#include <chrono>
#include <iostream>
#include <algorithm>

/**
 * RAW (Read-After-Write) Hazard Performance Analysis
 * Cross-platform compatible version (GCC/Clang/MSVC)
 * 
 * This code demonstrates different types of RAW hazards and optimization techniques:
 * - Arithmetic dependency chains vs independent operations
 * - Memory dependency chains vs optimized memory access
 * - Cross-platform vectorization hints and cache-friendly patterns
 * 
 * Compile flags:
 * GCC/Clang: -O3 -march=native -mavx2 -funroll-loops -ffast-math
 * MSVC: /O2 /arch:AVX2 /fp:fast
 */

// Cross-platform compiler detection and attributes
#ifdef _MSC_VER
#define NOINLINE __declspec(noinline)
#define RESTRICT __restrict
#define ALIGN(x) __declspec(align(x))
#include <intrin.h>
#define PREFETCH(addr, rw, locality) _mm_prefetch((const char*)(addr), _MM_HINT_T0)
#elif defined(__GNUC__) || defined(__clang__)
    #define NOINLINE __attribute__((noinline))
    #define RESTRICT __restrict__
    #define ALIGN(x) alignas(x)
    #define PREFETCH(addr, rw, locality) __builtin_prefetch(addr, rw, locality)
#else
    #define NOINLINE
    #define RESTRICT
    #define ALIGN(x)
    #define PREFETCH(addr, rw, locality) ((void)0)
#endif

/**
 * Example 1: RAW Hazard - Arithmetic Dependency Chain
 * 
 * This function creates a classic RAW hazard where each operation depends on
 * the result of the previous operation. The CPU cannot execute instructions
 * in parallel because each instruction must wait for the previous one to complete.
 * 
 * Pipeline behavior:
 * - sum = sum + data[i]  // Must wait for previous sum write
 * 
 * This creates a dependency chain that prevents instruction-level parallelism.
 */
NOINLINE
int raw_hazard_example(int* data, int size)
{
	int sum = 0;
	for (int i = 0; i < size; i++)
	{
		sum = sum + data[i]; // RAW: reading 'sum' immediately after writing
	}
	return sum;
}

/**
 * Example 2: No RAW Hazard - Independent Parallel Operations
 * 
 * This function breaks the dependency chain by using multiple independent
 * accumulators. Modern CPUs can execute multiple independent operations
 * simultaneously using superscalar execution and out-of-order execution.
 * 
 * Benefits:
 * - 8 independent addition operations can run in parallel
 * - Better utilization of multiple execution units
 * - Allows vectorization (SIMD) optimizations
 * - Reduces critical path length
 * 
 * The 8-way unrolling provides enough parallelism to saturate most CPU
 * arithmetic units while keeping register pressure manageable.
 */
NOINLINE
int no_raw_hazard_example(int* data, int size)
{
	int sum1 = 0, sum2 = 0, sum3 = 0, sum4 = 0;
	int sum5 = 0, sum6 = 0, sum7 = 0, sum8 = 0;

	// Process in chunks to avoid dependencies (8-way unroll)
	int i = 0;
	for (; i < size - 7; i += 8)
	{
		sum1 += data[i];	 // Independent - can execute in parallel
		sum2 += data[i + 1]; // Independent - can execute in parallel  
		sum3 += data[i + 2]; // Independent - can execute in parallel
		sum4 += data[i + 3]; // Independent - can execute in parallel
		sum5 += data[i + 4]; // Independent - can execute in parallel
		sum6 += data[i + 5]; // Independent - can execute in parallel
		sum7 += data[i + 6]; // Independent - can execute in parallel
		sum8 += data[i + 7]; // Independent - can execute in parallel
	}

	// Handle remaining elements (cleanup loop)
	for (; i < size; i++)
	{
		sum1 += data[i];
	}

	return sum1 + sum2 + sum3 + sum4 + sum5 + sum6 + sum7 + sum8;
}

/**
 * Example 3: Memory RAW Hazard - Sequential Dependency
 * 
 * This function demonstrates a memory-based RAW hazard where each array
 * element depends on the previous element. This creates a true dependency
 * that cannot be parallelized or vectorized.
 * 
 * Problem:
 * - arr[i] = arr[i-1] + 1  // Must read arr[i-1] after it was written
 * - Creates a dependency chain through memory
 * - Prevents vectorization and parallel execution
 * - Each iteration must complete before the next can begin
 * 
 * This pattern is common in recurrence relations and cumulative operations.
 */
NOINLINE
void memory_raw_hazard(int* arr, int size)
{
	for (int i = 1; i < size; i++)
	{
		arr[i] = arr[i - 1] + 1; // RAW: reading arr[i-1] after writing to it
	}
}

/**
 * Example 4: Optimized Memory Access - Breaking Memory Dependencies
 * 
 * This function reduces memory RAW hazards by using a temporary variable
 * to hold the previous value, reducing memory traffic and improving
 * cache locality.
 * 
 * Optimizations:
 * - Uses register (prev) instead of memory for dependency chain
 * - Reduces memory reads (arr[i-1] only read once)
 * - Better cache behavior due to sequential writes
 * - Compiler can optimize register usage more effectively
 * 
 * While the fundamental dependency still exists, register-to-register
 * operations are much faster than memory-to-memory operations.
 */
NOINLINE
void no_memory_raw_hazard(int* arr, int size)
{
	// Use temporary to break memory dependency chain
	int prev = arr[0];
	for (int i = 1; i < size; i++)
	{
		int current = prev + 1;
		arr[i] = current;
		prev = current;
	}
}

/**
 * Example 5: Cross-Platform Vectorization Hints
 * 
 * This function provides vectorization hints that work across different compilers.
 * Different compilers have different pragma syntax, so we use cross-platform
 * approaches like loop unrolling and restrict pointers.
 * 
 * Cross-platform optimizations:
 * - RESTRICT pointers help all compilers with aliasing analysis
 * - Manual loop unrolling works regardless of compiler
 * - Simple loop structure enables auto-vectorization
 * 
 * Expected optimizations:
 * - SIMD vectorization (SSE/AVX instructions)
 * - Better instruction scheduling due to unrolling
 * - More aggressive optimizations due to restrict hints
 */
NOINLINE
int vectorized_example(int* RESTRICT data, int size)
{
	int sum1 = 0, sum2 = 0, sum3 = 0, sum4 = 0, sum5 = 0, sum6 = 0, sum7 = 0, sum8 = 0;

	// Manual unrolling for cross-platform vectorization
	int i = 0;
	for (; i < size - 7; i += 8)
	{
		sum1 += data[i];
		sum2 += data[i + 1];
		sum3 += data[i + 2];
		sum4 += data[i + 3];
		sum5 += data[i + 4];
		sum6 += data[i + 5];
		sum7 += data[i + 6];
		sum8 += data[i + 7];
	}

	// Handle remaining elements
	for (; i < size; i++)
	{
		sum1 += data[i];
	}

	return sum1 + sum2 + sum3 + sum4 + sum5 + sum6 + sum7 + sum8;
}

/**
 * Example 6: Cross-Platform Cache-Friendly Memory Access
 * 
 * This function demonstrates cache-aware programming that works across
 * different compilers and platforms:
 * 1. Processing data in cache-line sized chunks
 * 2. Using cross-platform prefetching
 * 3. Minimizing cache misses through sequential access
 * 
 * Cache optimizations:
 * - CHUNK_SIZE = 16 ints = 64 bytes = typical cache line size
 * - Cross-platform prefetch macros
 * - Sequential access pattern maximizes cache line utilization
 * - Manual unrolling helps compiler optimization
 * 
 * Platform differences:
 * - MSVC: Uses _mm_prefetch with _MM_HINT_T0
 * - GCC/Clang: Uses __builtin_prefetch
 * - Fallback: No prefetching but still cache-friendly access pattern
 */
NOINLINE
void cache_friendly_copy(int* RESTRICT dst, const int* RESTRICT src, int size)
{
	// Process in cache-line sized chunks (64 bytes = 16 ints)
	const int CHUNK_SIZE = 16;

	int i = 0;
	for (; i < size - CHUNK_SIZE + 1; i += CHUNK_SIZE)
	{
		// Cross-platform prefetch next chunk
		PREFETCH(&src[i + CHUNK_SIZE], 0, 3);
		PREFETCH(&dst[i + CHUNK_SIZE], 1, 3);

		// Manual unrolling for better performance
		// Most compilers will vectorize this pattern
		for (int j = 0; j < CHUNK_SIZE; j += 4)
		{
			dst[i + j] = src[i + j];
			dst[i + j + 1] = src[i + j + 1];
			dst[i + j + 2] = src[i + j + 2];
			dst[i + j + 3] = src[i + j + 3];
		}
	}

	// Handle remaining elements (cleanup loop)
	for (; i < size; i++)
	{
		dst[i] = src[i];
	}
}

/**
 * Example 7: MSVC-Compatible Vectorization Example
 * 
 * This function uses techniques that MSVC's auto-vectorizer recognizes well:
 * - Simple loop structure
 * - Countable loops with known bounds
 * - No complex control flow
 * - Restrict pointers for aliasing information
 */
NOINLINE
int msvc_friendly_vectorized(int* RESTRICT data, int size)
{
	int sum = 0;

	// MSVC auto-vectorizer likes simple, countable loops
	for (int i = 0; i < size; i++)
	{
		sum += data[i];
	}

	return sum;
}

/**
 * Main Function - Cross-Platform Performance Benchmarking
 * 
 * This function runs all examples and measures performance across different
 * compilers and platforms to demonstrate RAW hazard impacts.
 * 
 * Cross-platform considerations:
 * - Uses standard library timing
 * - Static arrays to avoid heap allocation differences
 * - Cross-platform alignment macros
 * - Compiler-specific optimization flags documented
 */
int main()
{
	const int SIZE = 1000000;

	// Cross-platform aligned allocation
	ALIGN(32) static int data[1000000];
	ALIGN(32) static int dst[1000000];
	ALIGN(32) static int src[1000000];

	// Initialize test data
	for (int i = 0; i < SIZE; i++)
	{
		data[i] = i % 100;
		src[i] = i % 50;
	}

	auto start = std::chrono::high_resolution_clock::now();
	auto end = std::chrono::high_resolution_clock::now();

	std::cout << "Cross-Platform RAW Hazard Performance Analysis\n";
	std::cout << "==============================================\n";

#ifdef _MSC_VER
	std::cout << "Compiler: Microsoft Visual C++\n";
	std::cout << "Recommended flags: /O2 /arch:AVX2 /fp:fast\n\n";
#elif defined(__GNUC__)
    std::cout << "Compiler: GCC\n";
    std::cout << "Recommended flags: -O3 -march=native -mavx2 -funroll-loops\n\n";
#elif defined(__clang__)
    std::cout << "Compiler: Clang\n";
    std::cout << "Recommended flags: -O3 -march=native -mavx2 -funroll-loops\n\n";
#else
    std::cout << "Compiler: Unknown\n\n";
#endif

	// Test 1: RAW hazard (dependency chain)
	start = std::chrono::high_resolution_clock::now();
	volatile int result1 = raw_hazard_example(data, SIZE);
	end = std::chrono::high_resolution_clock::now();
	auto raw_time = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

	// Test 2: No RAW hazard (independent operations)
	start = std::chrono::high_resolution_clock::now();
	volatile int result2 = no_raw_hazard_example(data, SIZE);
	end = std::chrono::high_resolution_clock::now();
	auto no_raw_time = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

	// Test 3: Cross-platform vectorized
	start = std::chrono::high_resolution_clock::now();
	volatile int result3 = vectorized_example(data, SIZE);
	end = std::chrono::high_resolution_clock::now();
	auto vec_time = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

	// Test 4: MSVC-friendly vectorization
	start = std::chrono::high_resolution_clock::now();
	volatile int result4 = msvc_friendly_vectorized(data, SIZE);
	end = std::chrono::high_resolution_clock::now();
	auto msvc_vec_time = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

	// Test 5: Memory RAW hazard
	ALIGN(32) static int arr1[1000000];
	std::fill_n(arr1, SIZE, 1);
	start = std::chrono::high_resolution_clock::now();
	memory_raw_hazard(arr1, SIZE);
	end = std::chrono::high_resolution_clock::now();
	auto mem_raw_time = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

	// Test 6: Optimized memory access
	ALIGN(32) static int arr2[1000000];
	std::fill_n(arr2, SIZE, 1);
	start = std::chrono::high_resolution_clock::now();
	no_memory_raw_hazard(arr2, SIZE);
	end = std::chrono::high_resolution_clock::now();
	auto no_mem_raw_time = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

	// Test 7: Cache-friendly copy
	start = std::chrono::high_resolution_clock::now();
	cache_friendly_copy(dst, src, SIZE);
	end = std::chrono::high_resolution_clock::now();
	auto cache_time = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

	// Results
	std::cout << "Correctness Check:\n";
	std::cout << "RAW hazard result: " << result1 << "\n";
	std::cout << "No-RAW result: " << result2 << "\n";
	std::cout << "Vectorized result: " << result3 << "\n";
	std::cout << "MSVC-friendly result: " << result4 << "\n\n";

	std::cout << "Performance Results:\n";
	std::cout << "RAW hazard: " << raw_time.count() << " μs\n";
	std::cout << "No RAW hazard: " << no_raw_time.count() << " μs\n";
	std::cout << "Cross-platform vectorized: " << vec_time.count() << " μs\n";
	std::cout << "MSVC-friendly vectorized: " << msvc_vec_time.count() << " μs\n";
	std::cout << "Memory RAW hazard: " << mem_raw_time.count() << " μs\n";
	std::cout << "Optimized memory: " << no_mem_raw_time.count() << " μs\n";
	std::cout << "Cache-friendly copy: " << cache_time.count() << " μs\n\n";

	std::cout << "Speedup Analysis:\n";
	if (no_raw_time.count() > 0)
	{
		std::cout << "Breaking dependencies: " << (double)raw_time.count() / no_raw_time.count() << "x\n";
	}
	if (vec_time.count() > 0)
	{
		std::cout << "Cross-platform vectorization: " << (double)raw_time.count() / vec_time.count() << "x\n";
	}
	if (msvc_vec_time.count() > 0)
	{
		std::cout << "MSVC-friendly vectorization: " << (double)raw_time.count() / msvc_vec_time.count() << "x\n";
	}
	if (no_mem_raw_time.count() > 0)
	{
		std::cout << "Memory optimization: " << (double)mem_raw_time.count() / no_mem_raw_time.count() << "x\n";
	}

	return 0;
}
