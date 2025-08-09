#pragma once

#include <cassert>
#include "types.h"

#ifdef _DEBUG
#define WITH_ASSERTS 1
#else
#define WITH_ASSERTS 0
#endif 

struct Arena {
	u8* buffer;		// pointer to first memory position
	u64 used;		// allocated bytes
	u64 align;		// byte alignment
	u64 max;		// max size
};

Arena* ArenaAlloc(u64 cap) {
	Arena* arena = (Arena*)malloc(sizeof(Arena));

#if WITH_ASSERTS
	assert(arena);
#else
	if (arena == nullptr) 
	{
		return nullptr;
	}
#endif

	arena->buffer = (u8*)malloc(cap);
	if (arena->buffer == nullptr) {
		free(arena);
		return nullptr;
	}

	arena->used = 0;
	arena->align = 0;
	arena->max = cap;
	return arena;
}

void ArenaRelease(Arena* arena)
{
#if WITH_ASSERTS
	assert(arena);
#else
	if (arena == nullptr)
	{
		return;
	}
#endif

	free(arena->buffer);
	free(arena);
}

void ArenaSetAutoAlign(Arena* arena, u64 align)
{
#if WITH_ASSERTS
	assert(arena);
#else
	if (arena == nullptr)
	{
		return;
	}
#endif

	arena->align = align;
}

u64 ArenaPos(Arena* arena)
{
#if WITH_ASSERTS
	assert(arena);
#else
	if (arena == nullptr)
	{
		return 0;
	}
#endif
	return arena->used;
}

void* ArenaPushNoZero(Arena* arena, u64 size)
{
#if WITH_ASSERTS
	assert(arena);
#else
	if (arena == nullptr)
	{
		return nullptr;
	}
#endif

	if (arena->used + size > arena->max) 
	{ 
		return nullptr; 
	}

	u8* ptrPos = arena->buffer + arena->used;
	arena->used += size;
	return ptrPos;
}

void* ArenaPushAligner(Arena* arena, u64 alignment)
{
#if WITH_ASSERTS
	assert(arena);
#else
	if (arena == nullptr)
	{
		return nullptr;
	}
#endif
	return nullptr;
}

void* ArenaPush(Arena* arena, u64 size)
{
#if WITH_ASSERTS
	assert(arena);
#else
	if (arena == nullptr)
	{
		return nullptr;
	}
#endif

	arena->used += size;
	return arena->buffer + arena->used;
}

void ArenaPopTo(Arena* arena, u64 pos)
{
#if WITH_ASSERTS
	assert(arena);
#else
	if (arena == nullptr)
	{
		return;
	}
#endif
	arena->used = pos;
}

void ArenaPop(Arena* arena, u64 size)
{
#if WITH_ASSERTS
	assert(arena);
#else
	if (arena == nullptr)
	{
		return;
	}
#endif
	arena->used -= size;
}

void ArenaClear(Arena* arena)
{
#if WITH_ASSERTS
	assert(arena);
#else
	if (arena == nullptr)
	{
		return;
	}
#endif
	arena->used = 0;
}

#define PushArray(arena, type, count) (type*)ArenaPushNoZero((arena), sizeof(type)*(count))
#define PushArrayZero(arena, type, count) (type *)ArenaPush((arena), sizeof(type)*(count))
#define PushStruct(arena, type) PushArray((arena), (type), 1)
#define PushStructZero(arena, type) PushArrayZero((arena), (type), 1)
