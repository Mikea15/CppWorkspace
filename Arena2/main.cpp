#include <cstddef>
#include <cstdlib>
#include <new>
#include <memory>
#include <vector>
#include <chrono>
#include <iostream>
#include <numeric>
#include <random> 

// ------------------------- SimpleArena -------------------------
struct SimpleArena {
	char* buffer;
	size_t capacity;
	size_t offset;

	SimpleArena(size_t bytes)
		: buffer(static_cast<char*>(std::malloc(bytes)))
		, capacity(bytes)
		, offset(0)
	{
		if (!buffer) throw std::bad_alloc();
	}
	~SimpleArena() { std::free(buffer); }

	void* allocate(size_t nbytes, size_t alignment) {
		size_t current = reinterpret_cast<size_t>(buffer + offset);
		size_t misalign = current % alignment;
		size_t adjustment = misalign ? (alignment - misalign) : 0;
		size_t total = nbytes + adjustment;
		if (offset + total > capacity) throw std::bad_alloc();
		void* ptr = buffer + offset + adjustment;
		offset += total;
		return ptr;
	}

	void reset() { offset = 0; }
};

// ----------------------- ArenaAllocator ------------------------
template<typename T>
struct ArenaAllocator {
	using value_type = T;

	SimpleArena* arena;

	ArenaAllocator() noexcept : arena(nullptr) {}
	explicit ArenaAllocator(SimpleArena* a) noexcept : arena(a) {}

	template<typename U>
	ArenaAllocator(const ArenaAllocator<U>& other) noexcept
		: arena(other.arena) {
	}

	T* allocate(std::size_t n) {
		if (!arena)
			return static_cast<T*>(::operator new(n * sizeof(T)));
		void* ptr = arena->allocate(n * sizeof(T), alignof(T));
		return static_cast<T*>(ptr);
	}

	void deallocate(T* /*p*/, std::size_t /*n*/) noexcept {
		// no-op
	}

	template<typename U>
	struct rebind { using other = ArenaAllocator<U>; };
};

template<typename T, typename U>
bool operator==(const ArenaAllocator<T>& a, const ArenaAllocator<U>& b) noexcept {
	return a.arena == b.arena;
}
template<typename T, typename U>
bool operator!=(const ArenaAllocator<T>& a, const ArenaAllocator<U>& b) noexcept {
	return !(a == b);
}

// ---------------------- FreeListAllocator ----------------------
template<typename T>
struct FreeListAllocator {
	using value_type = T;

	struct FreeNode {
		FreeNode* next;
	};

	SimpleArena* arena;
	FreeNode* freeHead;

	FreeListAllocator() noexcept
		: arena(nullptr), freeHead(nullptr)
	{
	}
	explicit FreeListAllocator(SimpleArena* a) noexcept
		: arena(a), freeHead(nullptr)
	{
	}

	template<typename U>
	FreeListAllocator(const FreeListAllocator<U>& other) noexcept
		: arena(other.arena), freeHead(nullptr)
	{
	}

	T* allocate(std::size_t n) {
		if (n == 1 && freeHead) {
			FreeNode* node = freeHead;
			freeHead = freeHead->next;
			return reinterpret_cast<T*>(node);
		}
		if (arena) {
			void* ptr = arena->allocate(sizeof(T) * n, alignof(T));
			return static_cast<T*>(ptr);
		}
		return static_cast<T*>(::operator new(sizeof(T) * n));
	}

	void deallocate(T* p, std::size_t n) noexcept {
		if (n == 1) {
			FreeNode* node = reinterpret_cast<FreeNode*>(p);
			node->next = freeHead;
			freeHead = node;
		}
	}

	template<typename U>
	struct rebind { using other = FreeListAllocator<U>; };
};

template<typename T, typename U>
bool operator==(const FreeListAllocator<T>& a, const FreeListAllocator<U>& b) noexcept {
	return a.arena == b.arena;
}
template<typename T, typename U>
bool operator!=(const FreeListAllocator<T>& a, const FreeListAllocator<U>& b) noexcept {
	return !(a == b);
}

// -------------------------- Benchmark ---------------------------
constexpr size_t N_ELEMENTS = 1'000'000;
constexpr int NUM_RUNS = 5;

enum class TestType {
	PushSequential,
	RandomWrite,
	ClearAndRefill,
	RandomEraseInsert
};

template<typename VecFactory>
void benchmark(const char* label, TestType test, VecFactory makeVec) {
	using Clock = std::chrono::high_resolution_clock;
	std::vector<long long> durations;
	std::mt19937 rng(12345);

	for (int run = 0; run < NUM_RUNS; ++run) {
		auto start = Clock::now();

		auto vec = makeVec();
		switch (test) {
		case TestType::PushSequential:
			for (size_t i = 0; i < N_ELEMENTS; ++i)
				vec.push_back(static_cast<int>(i));
			break;

		case TestType::RandomWrite: {
			for (size_t i = 0; i < N_ELEMENTS; ++i)
				vec.push_back(0);
			std::uniform_int_distribution<> dist(0, N_ELEMENTS - 1);
			for (size_t i = 0; i < N_ELEMENTS; ++i)
				vec[dist(rng)] += 1;
			break;
		}

		case TestType::ClearAndRefill:
			for (size_t i = 0; i < N_ELEMENTS; ++i)
				vec.push_back(static_cast<int>(i));
			vec.clear();
			for (size_t i = 0; i < N_ELEMENTS; ++i)
				vec.push_back(static_cast<int>(i));
			break;

		case TestType::RandomEraseInsert: {
			for (size_t i = 0; i < N_ELEMENTS; ++i)
				vec.push_back(static_cast<int>(i));
			std::uniform_int_distribution<> dist(0, static_cast<int>(vec.size() - 1));
			for (size_t i = 0; i < 1000; ++i) {
				vec.erase(vec.begin() + dist(rng));
				vec.insert(vec.begin() + dist(rng), i);
			}
			break;
		}
		}

		volatile int sum = 0;
		for (size_t i = 0; i < vec.size(); ++i)
			sum += vec[i];

		auto end = Clock::now();
		auto us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
		durations.push_back(us);
	}

	long long avg = std::accumulate(durations.begin(), durations.end(), 0LL) / NUM_RUNS;
	std::cout << label << ": avg = " << avg << " µs\n";
}

void run_all_tests() {
	static SimpleArena arena1(N_ELEMENTS * sizeof(int) * NUM_RUNS * 4);
	static SimpleArena arena2(N_ELEMENTS * sizeof(int) * NUM_RUNS * 4);

	auto std_alloc = []() {
		return std::vector<int>{};
		};
	auto arena_alloc = []() {
		arena1.reset();
		return std::vector<int, ArenaAllocator<int>>{ ArenaAllocator<int>(&arena1) };
		};
	auto freelist_alloc = []() {
		arena2.reset();
		return std::vector<int, FreeListAllocator<int>>{ FreeListAllocator<int>(&arena2) };
		};

	for (auto test : {
		TestType::PushSequential,
		TestType::RandomWrite,
		TestType::ClearAndRefill,
		TestType::RandomEraseInsert
		}) {
		std::cout << "\n--- Test: ";
		switch (test) {
		case TestType::PushSequential: std::cout << "PushSequential\n"; break;
		case TestType::RandomWrite:    std::cout << "RandomWrite\n"; break;
		case TestType::ClearAndRefill: std::cout << "ClearAndRefill\n"; break;
		case TestType::RandomEraseInsert: std::cout << "RandomEraseInsert\n"; break;
		}

		benchmark("std::allocator", test, std_alloc);
		benchmark("ArenaAllocator", test, arena_alloc);
		benchmark("FreeListAllocator", test, freelist_alloc);
	}
}

int main() {
	run_all_tests();
	return 0;
}