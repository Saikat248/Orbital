#include "gui/ui.h"
#include "windows/OrbViewWindow.h"

#include "imgui.h"
#include "implot.h"
#include "raylib.h"
#include "rlImGui.h"

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>

#if defined(__linux__)
#include <unistd.h>
#endif

static bool InitOrb(int ScreenWidth, int ScreenHeight) {
	// do not set the FLAG_WINDOW_HIGHDPI flag, that scales a low res framebuffer up to the native resolution.
	// use the native resolution and scale your geometry.
	SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
	InitWindow(ScreenWidth, ScreenHeight, "Orbital");
	if (!IsWindowReady()) return false;
	SetTraceLogLevel(LOG_WARNING);
	SetTargetFPS(60);
	InitOrbitalUi();
	ImPlot::CreateContext();
	ImGui::GetIO().ConfigWindowsMoveFromTitleBarOnly = true;
	const char* home = std::getenv("HOME");
	static const std::string iniPath = home ? std::string(home) + "/.orbital/imgui.ini" : "imgui.ini";
	ImGui::GetIO().IniFilename = iniPath.c_str();
	return true;
}

static void ShutDownOrb(OrbViewWindow &MolView) {
	ImPlot::DestroyContext();
	rlImGuiShutdown();
	MolView.Shutdown();
	CloseWindow(); // Close window and OpenGL context
}

int main(int argc, char* argv[]) {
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

	ShutDownOrb(MolView);

	return 0;
}
