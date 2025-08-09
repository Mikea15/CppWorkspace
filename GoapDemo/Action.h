#pragma once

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
};