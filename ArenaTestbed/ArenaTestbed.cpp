#include <SDL2/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl2.h>
#include <imgui_impl_opengl3.h>
#include <GL/gl3w.h>
#include <vector>
#include <cstdlib>
#include <cstring>

#ifdef _DEBUG
#pragma comment(lib, "SDL2maind")
#else
#pragma comment(lib, "SDL2main")
#endif


// Simple Arena Allocator
class ArenaAllocator
{
public:
	ArenaAllocator(size_t size) : size_(size), used_(0)
	{
		memory_ = static_cast<char*>(malloc(size));
		memset(memory_, 0, size);
	}

	~ArenaAllocator()
	{
		free(memory_);
	}

	void* allocate(size_t bytes)
	{
		if (used_ + bytes > size_)
		{
			return nullptr; // Out of memory
		}
		void* ptr = memory_ + used_;
		used_ += bytes;
		return ptr;
	}

	void reset()
	{
		used_ = 0;
		memset(memory_, 0, size_);
	}

	size_t getUsed() const { return used_; }
	size_t getSize() const { return size_; }
	float getUsagePercent() const { return (float)used_ / (float)size_ * 100.0f; }
	char* getMemoryPtr() const { return memory_; }

	// size_t getObjectCount() const { return objects_.size(); }
	// float getMemoryUsage() const { return arena_.getUsagePercent(); }

private:
	char* memory_;
	size_t size_;
	size_t used_;
};

// Simple game object
struct GameObject
{
	float x, y;
	float vx, vy;
	ImU32 color;
	int id;

	char padding[100];

	void update()
	{
		x += vx;
		y += vy;

		// Bounce off edges
		if (x < 0 || x > 800) vx = -vx;
		if (y < 0 || y > 600) vy = -vy;

		x = fmax(0, fmin(800, x));
		y = fmax(0, fmin(600, y));
	}
};

class MemoryVisualizer
{
public:
	MemoryVisualizer() : arena_(1024 * 1024), nextId_(0), leftMouseHeld_(false), rightMouseHeld_(false), spawnTimer_(0),
	                     despawnTimer_(0)
	{
	} // 1MB arena

	void spawnObject(float mouseX, float mouseY)
	{
		GameObject* obj = static_cast<GameObject*>(arena_.allocate(sizeof(GameObject)));
		if (obj)
		{
			obj->x = mouseX;
			obj->y = mouseY;
			obj->vx = (rand() % 200 - 100) / 100.0f;
			obj->vy = (rand() % 200 - 100) / 100.0f;
			obj->color = IM_COL32(rand() % 255, rand() % 255, rand() % 255, 255);
			obj->id = nextId_++;
			objects_.push_back(obj);
		}
	}

	void handleMouseButton(int mouseX, int mouseY, bool leftButton, bool pressed, int windowWidth, int windowHeight)
	{
		if (leftButton)
		{
			leftMouseHeld_ = pressed;
			if (pressed)
			{
				// Immediate spawn on first press
				float gameX = (float)mouseX / windowWidth * 800.0f;
				float gameY = (float)mouseY / windowHeight * 600.0f;
				for (int i =0; i<100; i++)
					spawnObject(gameX, gameY);
				spawnTimer_ = SDL_GetTicks();
			}
		}
		else
		{
			rightMouseHeld_ = pressed;
			if (pressed)
			{
				// Immediate despawn on first press
				despawnObject();
				despawnTimer_ = SDL_GetTicks();
			}
		}
	}

	void despawnObject()
	{
		if (!objects_.empty())
		{
			objects_.pop_back();
			// Note: In a real arena, you might want to track allocations for proper cleanup
			// For this demo, we'll just reset the arena when it gets full
		}
	}

	void update()
	{
		for (auto* obj : objects_)
		{
			if (obj) obj->update();
		}

		// Handle continuous spawning/despawning
		const Uint32 currentTime = SDL_GetTicks();
		const Uint32 spawnInterval = 50; // milliseconds between spawns

		if (leftMouseHeld_ && currentTime - spawnTimer_ > spawnInterval)
		{
			int mouseX, mouseY;
			SDL_GetMouseState(&mouseX, &mouseY);
			int windowW, windowH;
			SDL_GetWindowSize(SDL_GetWindowFromID(1), &windowW, &windowH); // Assuming single window

			float gameX = (float)mouseX / windowW * 800.0f;
			float gameY = (float)mouseY / windowH * 600.0f;
			for (int i =0; i<100; i++)
				spawnObject(gameX, gameY);
			spawnTimer_ = currentTime;
		}

		if (rightMouseHeld_ && currentTime - despawnTimer_ > spawnInterval)
		{
			despawnObject();
			despawnTimer_ = currentTime;
		}
	}

	void render(SDL_Renderer* renderer, int windowWidth, int windowHeight)
	{
		// Draw objects directly with SDL
		for (auto* obj : objects_)
		{
			if (obj)
			{
				// Convert ImU32 color to SDL color
				Uint8 r = (obj->color >> IM_COL32_R_SHIFT) & 0xFF;
				Uint8 g = (obj->color >> IM_COL32_G_SHIFT) & 0xFF;
				Uint8 b = (obj->color >> IM_COL32_B_SHIFT) & 0xFF;
				Uint8 a = (obj->color >> IM_COL32_A_SHIFT) & 0xFF;

				SDL_SetRenderDrawColor(renderer, r, g, b, a);

				// Draw circle as filled rectangle (simple approximation)
				int radius = 5;
				int x = (int)(obj->x * windowWidth / 800.0f);
				int y = (int)(obj->y * windowHeight / 600.0f);

				SDL_Rect rect = {x - radius, y - radius, radius * 2, radius * 2};
				SDL_RenderFillRect(renderer, &rect);
			}
		}
	}

	void renderMemoryWidget()
	{
		ImGui::Begin("Arena Memory Visualizer");

		// Memory stats
		ImGui::Text("Arena Usage: %.1f%% (%zu / %zu bytes)",
		            arena_.getUsagePercent(), arena_.getUsed(), arena_.getSize());
		ImGui::Text("Objects: %zu", objects_.size());

		// Memory usage bar
		float progress = arena_.getUsagePercent() / 100.0f;
		ImGui::ProgressBar(progress, ImVec2(-1, 0));

		// Memory visualization
		ImGui::Text("Memory Layout:");
		ImDrawList* drawList = ImGui::GetWindowDrawList();
		ImVec2 canvasPos = ImGui::GetCursorScreenPos();
		ImVec2 canvasSize(400, 60);

		ImGui::InvisibleButton("memory_canvas", canvasSize);

		// Draw memory blocks
		size_t blockSize = sizeof(GameObject);
		size_t totalBlocks = arena_.getSize() / blockSize;
		size_t usedBlocks = objects_.size();

		float blockWidth = canvasSize.x / totalBlocks;

		// Group blocks for visualization (e.g., 1000 blocks per visual block)
		const size_t blocksPerVisual = 1000;
		size_t visualBlocks = (totalBlocks + blocksPerVisual - 1) / blocksPerVisual; // Ceiling division
		float visualBlockWidth = canvasSize.x / visualBlocks;

		for (size_t i = 0; i < visualBlocks; ++i)
		{
			ImVec2 blockPos(canvasPos.x + i * visualBlockWidth, canvasPos.y);
			ImVec2 blockEnd(blockPos.x + visualBlockWidth - 1, blockPos.y + canvasSize.y);

			// Calculate how many blocks this visual block represents
			size_t startBlock = i * blocksPerVisual;
			size_t endBlock = fmin(startBlock + blocksPerVisual, totalBlocks);
			size_t usedInThisVisual = 0;

			if (startBlock < usedBlocks)
			{
				usedInThisVisual = fmin(usedBlocks - startBlock, endBlock - startBlock);
			}

			// Color based on usage ratio within this visual block
			float usageRatio = (float)usedInThisVisual / (float)(endBlock - startBlock);
			ImU32 color;

			if (usageRatio == 0.0f)
			{
				color = IM_COL32(100, 100, 100, 255); // Completely free - gray
			}
			else if (usageRatio == 1.0f)
			{
				color = IM_COL32(255, 100, 100, 255); // Completely used - red
			}
			else
			{
				// Partially used - blend between gray and red
				int red = (int)(100 + 155 * usageRatio);
				int green = (int)(100 * (1.0f - usageRatio));
				int blue = (int)(100 * (1.0f - usageRatio));
				color = IM_COL32(red, green, blue, 255);
			}

			drawList->AddRectFilled(blockPos, blockEnd, color);
			drawList->AddRect(blockPos, blockEnd, IM_COL32(0, 0, 0, 255));
		}

		// Controls
		ImGui::Separator();
		ImGui::Text("Hold Left Click: Continuously Spawn Objects");
		ImGui::Text("Hold Right Click: Continuously Despawn Objects");

		if (ImGui::Button("Reset Arena"))
		{
			arena_.reset();
			objects_.clear();
			nextId_ = 0;
		}

		// Detailed memory info
		if (ImGui::CollapsingHeader("Detailed Memory Info"))
		{
			ImGui::Text("Block Size: %zu bytes", sizeof(GameObject));
			ImGui::Text("Total Blocks: %zu", arena_.getSize() / sizeof(GameObject));
			ImGui::Text("Used Blocks: %zu", objects_.size());
			ImGui::Text("Free Blocks: %zu", (arena_.getSize() / sizeof(GameObject)) - objects_.size());
			ImGui::Text("Fragmentation: None (Linear Allocator)");
		}

		ImGui::End();

		// Game canvas
		ImGui::Begin("Game Canvas");
		ImVec2 canvas_size = ImGui::GetContentRegionAvail();
		if (canvas_size.x < 50.0f) canvas_size.x = 50.0f;
		if (canvas_size.y < 50.0f) canvas_size.y = 50.0f;

		ImVec2 canvas_pos = ImGui::GetCursorScreenPos();
		ImDrawList* canvas_draw_list = ImGui::GetWindowDrawList();
		canvas_draw_list->AddRectFilled(canvas_pos,
		                                ImVec2(canvas_pos.x + canvas_size.x, canvas_pos.y + canvas_size.y),
		                                IM_COL32(50, 50, 50, 255));

		// Handle mouse input
		ImGui::InvisibleButton("canvas", canvas_size,
		                       ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);

		if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
		{
			ImVec2 mousePos = ImGui::GetMousePos();
			float relX = (mousePos.x - canvas_pos.x) / canvas_size.x * 800.0f;
			float relY = (mousePos.y - canvas_pos.y) / canvas_size.y * 600.0f;
			for (int i =0; i<100; i++)
				spawnObject(relX, relY);
		}

		if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
		{
			despawnObject();
		}

		// Render objects on canvas
		for (auto* obj : objects_)
		{
			if (obj)
			{
				ImVec2 pos(canvas_pos.x + obj->x * canvas_size.x / 800.0f,
				           canvas_pos.y + obj->y * canvas_size.y / 600.0f);
				canvas_draw_list->AddCircleFilled(pos, 5.0f, obj->color);
			}
		}

		ImGui::End();
	}

private:
	ArenaAllocator arena_;
	std::vector<GameObject*> objects_;
	int nextId_;
	bool leftMouseHeld_;
	bool rightMouseHeld_;
	Uint32 spawnTimer_;
	Uint32 despawnTimer_;
};

int main(int argc, char* argv[])
{
	// Initialize SDL
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0)
	{
		return -1;
	}

	// Create window with SDL renderer
	SDL_Window* window = SDL_CreateWindow("Arena Memory Visualizer",
	                                      SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
	                                      1200, 800, SDL_WINDOW_RESIZABLE);

	SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
	if (!renderer)
	{
		SDL_DestroyWindow(window);
		SDL_Quit();
		return -1;
	}

	// Only create OpenGL context if we need ImGui
	SDL_GLContext gl_context = nullptr;
	bool use_imgui = true;

	if (use_imgui)
	{
		// Set OpenGL attributes
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
		SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
		SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
		SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

		// Recreate window with OpenGL support
		SDL_DestroyRenderer(renderer);
		SDL_DestroyWindow(window);

		window = SDL_CreateWindow("Arena Memory Visualizer",
		                          SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
		                          1200, 800, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);

		gl_context = SDL_GL_CreateContext(window);
		if (!gl_context)
		{
			printf("Failed to create OpenGL context: %s\n", SDL_GetError());
			use_imgui = false;
			// Recreate SDL renderer
			renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
		}
		else
		{
			SDL_GL_MakeCurrent(window, gl_context);
			SDL_GL_SetSwapInterval(1);

			// Try to initialize OpenGL loader
			if (gl3wInit() != 0)
			{
				printf("Failed to initialize OpenGL loader, falling back to SDL-only mode\n");
				use_imgui = false;
				SDL_GL_DeleteContext(gl_context);
				gl_context = nullptr;
				// Recreate SDL renderer
				renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
			}
		}
	}

	// Setup Dear ImGui context only if OpenGL is available
	if (use_imgui)
	{
		IMGUI_CHECKVERSION();
		ImGui::CreateContext();
		ImGuiIO& io = ImGui::GetIO();
		(void)io;
		io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

		// Setup Dear ImGui style
		ImGui::StyleColorsDark();

		// Setup Platform/Renderer backends
		ImGui_ImplSDL2_InitForOpenGL(window, gl_context);
		ImGui_ImplOpenGL3_Init("#version 130");
	}

	// Our state
	MemoryVisualizer visualizer;
	bool done = false;
	int windowWidth, windowHeight;

	// Main loop
	while (!done)
	{
		SDL_Event event;
		while (SDL_PollEvent(&event))
		{
			ImGui_ImplSDL2_ProcessEvent(&event);

			if (event.type == SDL_QUIT)
			{
				done = true;
			}
			else if (event.type == SDL_MOUSEBUTTONDOWN)
			{
				SDL_GetWindowSize(window, &windowWidth, &windowHeight);
				if (event.button.button == SDL_BUTTON_LEFT)
				{
					visualizer.handleMouseButton(event.button.x, event.button.y, true, true, windowWidth, windowHeight);
				}
				else if (event.button.button == SDL_BUTTON_RIGHT)
				{
					visualizer.handleMouseButton(event.button.x, event.button.y, false, true, windowWidth,
					                             windowHeight);
				}
			}
			else if (event.type == SDL_MOUSEBUTTONUP)
			{
				SDL_GetWindowSize(window, &windowWidth, &windowHeight);
				if (event.button.button == SDL_BUTTON_LEFT)
				{
					visualizer.handleMouseButton(event.button.x, event.button.y, true, false, windowWidth,
					                             windowHeight);
				}
				else if (event.button.button == SDL_BUTTON_RIGHT)
				{
					visualizer.handleMouseButton(event.button.x, event.button.y, false, false, windowWidth,
					                             windowHeight);
				}
			}
		}

		SDL_GetWindowSize(window, &windowWidth, &windowHeight);

		// Clear screen with dark background
		SDL_SetRenderDrawColor(renderer, 30, 30, 30, 255);
		SDL_RenderClear(renderer);

		// Update and render game objects with SDL
		visualizer.update();
		visualizer.render(renderer, windowWidth, windowHeight);

		// Print basic stats to console if ImGui is not available
		if (!use_imgui)
		{
			static int frameCount = 0;
			// if (frameCount % 60 == 0) { // Print every 60 frames
			//     printf("Objects: %zu, Memory Usage: %.1f%%\n", 
			//            visualizer.getObjectCount(), visualizer.getMemoryUsage());
			// }
			frameCount++;
		}

		// Start ImGui frame for UI overlay (only if available)
		if (use_imgui)
		{
			ImGui_ImplOpenGL3_NewFrame();
			ImGui_ImplSDL2_NewFrame();
			ImGui::NewFrame();

			// Render ImGui widgets
			visualizer.renderMemoryWidget();

			// Render ImGui
			ImGui::Render();
			glViewport(0, 0, windowWidth, windowHeight);
			glClearColor(0.0f, 0.0f, 0.0f, 0.0f); // Transparent for overlay
			glClear(GL_COLOR_BUFFER_BIT);
		}

		// Present SDL rendering
		SDL_RenderPresent(renderer);

		// Present ImGui rendering if available
		if (use_imgui && gl_context)
		{
			ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
			SDL_GL_SwapWindow(window);
		}
	}

	// Cleanup
	if (use_imgui)
	{
		ImGui_ImplOpenGL3_Shutdown();
		ImGui_ImplSDL2_Shutdown();
		ImGui::DestroyContext();
	}

	if (renderer) SDL_DestroyRenderer(renderer);
	if (gl_context) SDL_GL_DeleteContext(gl_context);
	SDL_DestroyWindow(window);
	SDL_Quit();

	return 0;
}
