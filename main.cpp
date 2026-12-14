#include "gui/ui.h"
#include "viewport/OrbViewWindow.h"

#include "imgui.h"
#include "implot.h"
#include "raylib.h"
#include "rlImGui.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#if defined(__linux__)
#include <unistd.h>
#endif

namespace {
FILE* raylibLogFile = nullptr;
OrbViewWindow* webView = nullptr;

void DrawFrame() {
	BeginDrawing();
	ClearBackground({15, 20, 30, 255});
	rlImGuiBegin();
	const bool exitRequested = DrawMenuBar(*webView);
	DrawMainWindow(*webView);
	rlImGuiEnd();
	EndDrawing();
	#ifdef __EMSCRIPTEN__
	if (exitRequested) emscripten_cancel_main_loop();
	#endif
}

void WriteRaylibLog(int, const char* text, va_list args) {
	if (!raylibLogFile || !text) return;
	vfprintf(raylibLogFile, text, args);
	fflush(raylibLogFile);
}

void InitializeRaylibLogging() {
	const char* home = std::getenv("HOME");
	if (home && *home) {
		const std::filesystem::path logDirectory = std::filesystem::path(home) / ".orbital";
		std::error_code error;
		std::filesystem::create_directories(logDirectory, error);
		if (!error) raylibLogFile = std::fopen((logDirectory / "raylib.log").string().c_str(), "w");
	}
	SetTraceLogCallback(WriteRaylibLog);
}
}

static bool InitOrb(int ScreenWidth, int ScreenHeight) {
	// do not set the FLAG_WINDOW_HIGHDPI flag, that scales a low res framebuffer up to the native resolution.
	// use the native resolution and scale your geometry.
	SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
	InitWindow(ScreenWidth, ScreenHeight, "Orbital");
	if (!IsWindowReady()) return false;
	SetTraceLogLevel(LOG_WARNING);
	SetTargetFPS(60);
	InitOrbitalUi();
	ImGui::GetIO().ConfigWindowsMoveFromTitleBarOnly = true;
	const char* home = std::getenv("HOME");
	static const std::string iniPath = home ? std::string(home) + "/.orbital/imgui.ini" : "imgui.ini";
	ImGui::GetIO().IniFilename = iniPath.c_str();
	return true;
}

static void ShutDownOrb(OrbViewWindow &MolView) {
	MolView.Shutdown();
	if (ImPlot::GetCurrentContext()) ImPlot::DestroyContext();
	rlImGuiShutdown();
	CloseWindow(); // Close window and OpenGL context
	if (raylibLogFile) {
		std::fclose(raylibLogFile);
		raylibLogFile = nullptr;
	}
}

int main(int argc, char* argv[]) {
	InitializeRaylibLogging();
	// Load the xyz file
	std::string moleculeFile;
	if (argc > 1) {
		moleculeFile = argv[1];  // take the first command line argument
	} else {
		moleculeFile = std::string(GetApplicationDirectory()) + "trj.xyz";
	}
	// Initialization
	//--------------------------------------------------------------------------------------
	SetTraceLogLevel(LOG_INFO); // Include raylib's OpenGL renderer in the startup log.
	int ScreenWidth = 1200;
	int ScreenHeight = 700;
	if (!InitOrb(ScreenWidth, ScreenHeight)) {
#if defined(__linux__)
		if (!std::getenv("LIBGL_ALWAYS_SOFTWARE") &&
			(std::getenv("WAYLAND_DISPLAY") || std::getenv("DISPLAY"))) {
			// Mesa reads its renderer settings during initialization.
			if (setenv("LIBGL_ALWAYS_SOFTWARE", "1", 1) == 0) {
				std::cerr << "OpenGL initialization failed. Retrying with Mesa software rendering.\n";
				execv("/proc/self/exe", argv);
				std::perror("Could not restart Orbital");
			}
		}
#endif
		std::cerr << "Orbital could not open a window with OpenGL 3.3.\n";
		return EXIT_FAILURE;
	}

	OrbViewWindow MolView(moleculeFile);
	MolView.Setup();
	MolView.Open = true;

	#ifdef __EMSCRIPTEN__
	webView = &MolView;
	emscripten_set_main_loop(DrawFrame, 0, 1);
	#else
	bool exitRequested = false;
	while (!exitRequested && !WindowShouldClose()) {
		BeginDrawing();
		ClearBackground({15, 20, 30, 255});

		rlImGuiBegin();
		exitRequested = DrawMenuBar(MolView);
		DrawMainWindow(MolView);
		rlImGuiEnd();
		EndDrawing();
	}
	#endif

	ShutDownOrb(MolView);

	return 0;
}
