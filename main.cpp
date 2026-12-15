#include "gui/MoleculeTabs.h"
#include "gui/ui.h"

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
#ifndef __EMSCRIPTEN__
FILE* raylibLogFile = nullptr;
#endif

bool DrawFrame(MoleculeTabs& tabs) {
	BeginDrawing();
	ClearBackground({15, 20, 30, 255});
	rlImGuiBegin();
	const bool exitRequested = DrawMenuBar(tabs);
	DrawMainWindow(tabs);
	rlImGuiEnd();
	EndDrawing();
	return exitRequested;
}

#ifndef __EMSCRIPTEN__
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
#endif
}

static bool InitOrb(int ScreenWidth, int ScreenHeight) {
	// do not set the FLAG_WINDOW_HIGHDPI flag, that scales a low res framebuffer up to the native resolution.
	// use the native resolution and scale your geometry.
	#ifdef __EMSCRIPTEN__
	// Some browser graphics backends can create a WebGL 2 context only without multisampling.
	SetConfigFlags(FLAG_WINDOW_RESIZABLE);
	#else
	SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
	#endif
	InitWindow(ScreenWidth, ScreenHeight, "Orbital");
	if (!IsWindowReady()) return false;
	SetTraceLogLevel(LOG_WARNING);
	#ifndef __EMSCRIPTEN__
	SetTargetFPS(60);
	#endif
	InitOrbitalUi();
	ImGui::GetIO().ConfigWindowsMoveFromTitleBarOnly = true;
	const char* home = std::getenv("HOME");
	static const std::string iniPath = home ? std::string(home) + "/.orbital/imgui.ini" : "imgui.ini";
	ImGui::GetIO().IniFilename = iniPath.c_str();
	OrbViewWindow::RegisterSettings();
	ImGui::LoadIniSettingsFromDisk(iniPath.c_str());
	return true;
}

static void ShutDownOrb(MoleculeTabs& tabs) {
	if (ImGui::GetIO().IniFilename) ImGui::SaveIniSettingsToDisk(ImGui::GetIO().IniFilename);
	tabs.Shutdown();
	if (ImPlot::GetCurrentContext()) ImPlot::DestroyContext();
	ShutdownOrbitalUi();
	CloseWindow(); // Close window and OpenGL context
	#ifndef __EMSCRIPTEN__
	if (raylibLogFile) {
		std::fclose(raylibLogFile);
		raylibLogFile = nullptr;
	}
	#endif
}

int main(int argc, char* argv[]) {
	#ifndef __EMSCRIPTEN__
	InitializeRaylibLogging();
	#endif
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
		#ifdef __EMSCRIPTEN__
		constexpr const char* message = "Orbital could not initialize WebGL 2. Check your browser's graphics settings.";
		std::cerr << message << '\n';
		EM_ASM({
			const error = document.createElement('p');
			error.id = 'orbital-startup-error';
			error.setAttribute('role', 'alert');
			error.textContent = UTF8ToString($0);
			const canvas = Module['canvas'];
			canvas.insertAdjacentElement('beforebegin', error);
			canvas.hidden = true;
		}, message);
		#else
		std::cerr << "Orbital could not open a window with OpenGL 3.3.\n";
		#endif
		return EXIT_FAILURE;
	}

	static MoleculeTabs tabs;
	tabs.Setup();
	if (!tabs.Open(moleculeFile)) std::cerr << "Failed to load molecule file: " << moleculeFile << '\n';

	#ifdef __EMSCRIPTEN__
	emscripten_set_main_loop_arg([](void* context) {
		auto& webTabs = *static_cast<MoleculeTabs*>(context);
		if (DrawFrame(webTabs)) {
			emscripten_cancel_main_loop();
			ShutDownOrb(webTabs);
		}
	}, &tabs, 0, 1);
	#else
	while (!WindowShouldClose()) {
		if (DrawFrame(tabs)) break;
	}
	ShutDownOrb(tabs);
	#endif

	return 0;
}
