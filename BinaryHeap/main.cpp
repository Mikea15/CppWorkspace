/*
 * ╔═══════════════════════════════════════════════════════════════════════════════╗
 * ║                            BINARY HEAP IMPLEMENTATION                         ║
 * ╚═══════════════════════════════════════════════════════════════════════════════╝
 *
 * Binary Heap Structure (Min-Heap Example):
 *
 *           0
 *        ╱     ╲
 *       4       15
 *     ╱   ╲   ╱
 *    20   10 30
 *
 * Array Representation: [0, 4, 15, 20, 10, 30]
 *
 * Navigation Formulas:
 * ┌─────────────────────────────────────────────────────────────────────────────┐
 * │ For element at index i:                                                     │
 * │   Parent:      (i - 1) / 2                                                 │
 * │   Left Child:  2 * i + 1                                                   │
 * │   Right Child: 2 * i + 2                                                   │
 * └─────────────────────────────────────────────────────────────────────────────┘
 *
 * Time Complexities:
 * ┌──────────────┬─────────────┬──────────────────────────────────────────────┐
 * │ Operation    │ Complexity  │ Description                                  │
 * ├──────────────┼─────────────┼──────────────────────────────────────────────┤
 * │ Insert       │ O(log n)    │ Add element, bubble up to maintain property │
 * │ Extract Min  │ O(log n)    │ Remove root, bubble down from replacement   │
 * │ Get Min      │ O(1)        │ Access root element directly                │
 * │ Heapify      │ O(n)        │ Build heap from unordered array            │
 * └──────────────┴─────────────┴──────────────────────────────────────────────┘
 */

#include <iostream>
#include <vector>
#include <queue>
#include <set>
#include <chrono>
#include <random>
#include <algorithm>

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

template<
	typename T,
	typename Allocator = std::allocator<T>,
	typename Struct = std::vector<T, Allocator>
>
class BinaryHeap {
private:
	Struct heap;  // Dynamic array to store heap elements

	int parent(int i) { return (i - 1) / 2; }
	int leftChild(int i) { return 2 * i + 1; }
	int rightChild(int i) { return 2 * i + 2; }

	void heapifyUp(int index) {
		while (index > 0 && heap[parent(index)] > heap[index]) {
			std::swap(heap[index], heap[parent(index)]);
			index = parent(index);
		}
	}

	void heapifyDown(int index) {
		int minIndex = index;
		int left = leftChild(index);
		int right = rightChild(index);

		// Find the smallest among current node and its children
		if (left < heap.size() && heap[left] < heap[minIndex]) {
			minIndex = left;
		}

		if (right < heap.size() && heap[right] < heap[minIndex]) {
			minIndex = right;
		}

		// If smallest is not current node, swap and continue
		if (index != minIndex) {
			std::swap(heap[index], heap[minIndex]);
			heapifyDown(minIndex);
		}
	}

public:
	// Constructor forwarding allocator to vector
	explicit BinaryHeap(const Allocator& alloc = Allocator()) : heap(alloc) {}

	void insert(const T& value) {
		heap.push_back(value);
		heapifyUp(heap.size() - 1);
	}

	T extractMin() {
		if (heap.empty()) {
			throw std::runtime_error("Heap is empty");
		}

		T minVal = heap[0];
		heap[0] = heap.back();
		heap.pop_back();

		if (!heap.empty()) {
			heapifyDown(0);
		}

		return minVal;
	}

	T getMin() const {
		if (heap.empty()) {
			throw std::runtime_error("Heap is empty");
		}
		return heap[0];
	}

	bool empty() const { return heap.empty(); }
	size_t size() const { return heap.size(); }

	void printHeap() const {
		std::cout << "Heap Array: [";
		for (size_t i = 0; i < heap.size(); ++i) {
			std::cout << heap[i];
			if (i < heap.size() - 1) std::cout << ", ";
		}
		std::cout << "]" << std::endl;

		// Visual tree representation for small heaps
		if (heap.size() <= 15) {
			printTree();
		}
	}

private:

	void printTree() const {
		if (heap.empty()) return;

		std::cout << "Tree Structure:" << std::endl;
		size_t levels = 0;
		size_t temp = heap.size();
		while (temp > 0) { levels++; temp /= 2; }

		size_t index = 0;
		for (size_t level = 0; level < levels && index < heap.size(); ++level) {
			size_t elementsInLevel = static_cast<size_t>(1) << level;  // 2^level
			size_t spaces = (1 << (levels - level - 1)) * 2;

			// Print leading spaces
			for (size_t i = 0; i < spaces - 1; ++i) std::cout << " ";

			// Print elements in this level
			for (size_t i = 0; i < elementsInLevel && index < heap.size(); ++i) {
				std::cout << heap[index++];
				if (i < elementsInLevel - 1 && index < heap.size()) {
					for (size_t j = 0; j < spaces * 2 - 1; ++j) std::cout << " ";
				}
			}
			std::cout << std::endl;
		}
		std::cout << std::endl;
	}
};

// Performance testing function template
template<typename Container>
double timeInsertion(Container& container, const std::vector<int>& data) {
	auto start = std::chrono::high_resolution_clock::now();

	for (int val : data) {
		if constexpr (std::is_same_v<Container, std::priority_queue<int, std::vector<int>, std::greater<int>>>) {
			container.push(val);
		}
		else if constexpr (std::is_same_v<Container, std::multiset<int>>) {
			container.insert(val);
		}
		else {
			container.insert(val);
		}
	}

	auto end = std::chrono::high_resolution_clock::now();
	return std::chrono::duration<double, std::milli>(end - start).count();
}

template<typename Container>
double timeExtraction(Container& container) {
	auto start = std::chrono::high_resolution_clock::now();

	while (!container.empty()) {
		if constexpr (std::is_same_v<Container, std::priority_queue<int, std::vector<int>, std::greater<int>>>) {
			container.pop();
		}
		else if constexpr (std::is_same_v<Container, std::multiset<int>>) {
			container.erase(container.begin());
		}
		else {
			container.extractMin();
		}
	}

	auto end = std::chrono::high_resolution_clock::now();
	return std::chrono::duration<double, std::milli>(end - start).count();
}

int main() {
	std::cout << "╔═══════════════════════════════════════════════════════════════════╗" << std::endl;
	std::cout << "║                        BINARY HEAP DEMO                           ║" << std::endl;
	std::cout << "╚═══════════════════════════════════════════════════════════════════╝" << std::endl;

	// Basic functionality demonstration
	BinaryHeap<int> heap;

	std::cout << "\n🔹 Inserting elements: 10, 4, 15, 20, 0, 30" << std::endl;
	std::cout << "   Watching heap structure change with each insertion...\n" << std::endl;

	std::vector<int> values = { 10, 4, 15, 20, 0, 30 };
	for (int val : values) {
		std::cout << "Inserting " << val << ":" << std::endl;
		heap.insert(val);
		heap.printHeap();
	}

	std::cout << "🔹 Current minimum element: " << heap.getMin() << std::endl;

	std::cout << "\n🔹 Extracting all elements in sorted order:" << std::endl;
	std::cout << "   Sorted sequence: ";
	while (!heap.empty()) {
		std::cout << heap.extractMin() << " ";
	}
	std::cout << std::endl;

	// Performance comparison section
	std::cout << "\n╔═══════════════════════════════════════════════════════════════════╗" << std::endl;
	std::cout << "║                      PERFORMANCE COMPARISON                       ║" << std::endl;
	std::cout << "╚═══════════════════════════════════════════════════════════════════╝" << std::endl;

	const int TEST_SIZE = 50000;
	std::vector<int> testData;
	testData.reserve(TEST_SIZE);

	// Generate random test data
	std::random_device rd;
	std::mt19937 gen(rd());
	std::uniform_int_distribution<> dis(1, 100000);

	for (int i = 0; i < TEST_SIZE; ++i) {
		testData.push_back(dis(gen));
	}

	std::cout << "Testing with " << TEST_SIZE << " random elements\n" << std::endl;

	// Test our Custom Binary Heap
	{
		BinaryHeap<int> heap;
		double insertTime = timeInsertion(heap, testData);
		double extractTime = timeExtraction(heap);
		printf("│ Custom Binary Heap          │ %8.2f    │ %8.2f    │ %8.2f    │\n",
			insertTime, extractTime, insertTime + extractTime);
	}

	// Test Custom Binary with Arean Allocator (min-heap)
	{
		SimpleArena arena(TEST_SIZE * sizeof(int));

		ArenaAllocator<int> arenaAlloc(&arena);
		// Create heap with vector using ArenaAllocator
		BinaryHeap<int, ArenaAllocator<int>> heap(arenaAlloc);

		arena.reset();
		double insertTime = timeInsertion(heap, testData);
		arena.reset();
		double extractTime = timeExtraction(heap);
		printf("│ Binary Heap with Arena Alloc         │ %8.2f    │ %8.2f    │ %8.2f    │\n",
			insertTime, extractTime, insertTime + extractTime);
	}
	
	// Test std::priority_queue (min-heap)
	{
		std::priority_queue<int, std::vector<int>, std::greater<int>> pq;
		double insertTime = timeInsertion(pq, testData);
		double extractTime = timeExtraction(pq);
		printf("│ std::priority_queue         │ %8.2f    │ %8.2f    │ %8.2f    │\n",
			insertTime, extractTime, insertTime + extractTime);
	}

	// Test std::multiset (balanced BST)
	{
		std::multiset<int> ms;
		double insertTime = timeInsertion(ms, testData);
		double extractTime = timeExtraction(ms);
		printf("│ std::multiset (BST)         │ %8.2f    │ %8.2f    │ %8.2f    │\n",
			insertTime, extractTime, insertTime + extractTime);
	}

	return 0;
}