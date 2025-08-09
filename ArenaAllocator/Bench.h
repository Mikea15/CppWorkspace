#pragma once

#include <chrono>
#include <iostream>
#include <string>

class Bench
{
public:
	// Constructor
	explicit Bench(
		const std::string& name = "Unnamed Benchmark",
		bool print = true
	) : m_name(name), m_print(print) {
		start = std::chrono::high_resolution_clock::now();
	}

	// Destructor - calculates and optionally prints duration
	~Bench() {
		auto end = std::chrono::high_resolution_clock::now();
		auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);

		if (m_print) {
			std::cout << "Benchmark [" << m_name << "]: " << duration.count() << " ms\n";
		}
	}

private:
	std::chrono::high_resolution_clock::time_point start;
	std::string m_name;
	bool m_print;
};