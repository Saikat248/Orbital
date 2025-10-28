#include "raylib.h"
#include "rlgl.h"
#include "raymath.h"
#include "imgui.h"
#include "rlImGui.h"
#include "rlImGuiColors.h"
#include "main_menu.h"
#include "loader.h"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <numeric>
#include <cstdlib>
#include "implot.h"
#include "atomic_data.h"
// #include "gui/ui.h"
#include "Measurement.h"
#include "rendering/BallAndStickRender.h"
#include "rendering/ShaderAssets.h"
#include "MouseControl.h"
#include "windows/DefaultViewWindow.h"


bool Quit = false;
// bool ImGuiDemoOpen = false;


class MolViewWindow : public DefaultViewWindow {
public:
	MolViewWindow(const std::string& filepath) : xyzPath(filepath) {}
	std::string xyzPath;
	Camera3D Camera = {0};
	Vector2 lastMousePos = {0};
	bool isDragging = false;
	Quaternion rotation = QuaternionIdentity();

	std::vector<std::vector<Atom>> frames;  // multiple frames
	std::vector<double> energies;           // one energy per frame
	int currentFrame = 0;
	std::vector<Atom> atoms;  // current frame atoms
	Vector3 com = {0};
	std::vector<Bond> bonds;

	bool rotationMode = true;
	bool showLabels = false;
	Font font = GetFontDefault();

	bool showDistance = false;
	std::string distanceLabel = "";

	bool showDihedral = false;
	std::string dihedLabel = "";

	bool showEnergyPlot = false;
	int lastPlottedFrame = -1;
	ShaderAssets assets;
	Measurement measurement;

	void SetupFromXYZ(const std::string& path) {
		XYZTrajectory traj = loadXYZTrajectory(path); // function you wrote earlier
		if (traj.frames.empty()) {
			std::cerr << "Failed to load any atoms from: " << path << "\n";
			return;
		}

		frames = traj.frames;
		energies = traj.energies;
		currentFrame = 0;

		atoms = frames[currentFrame];
		com = CenterOfMolecule(atoms);
		CalculateBonds(atoms, bonds, 0.5f);  // update bond list
	}

	void Setup() override
	{
		const char* home = getenv("HOME");
		Camera.fovy = 45;
		Camera.position =  (Vector3){ 0.0f, 0.0f, 20.0f };
		Camera.up = (Vector3){ 0.0f, 1.0f, 0.0f };
		Camera.projection = CAMERA_PERSPECTIVE;

		Camera.target = com; // (Vector3){ 0.0f, 0.0f, 0.0f };
		assets.LoadShaders(home);
		ViewTexture = LoadRenderTexture(400, 400); // Initial placeholder size
		// set up shader
		// Load mesh and model


		if (home != nullptr) {
			std::string fontPath = std::string(home) + "/.visz/font/Inter-Bold.ttf";
			font = LoadFont(fontPath.c_str());
		} else {
			std::cout << "Fallback to default font " << "\n";
		}
		// font = LoadFont("/Users/saikat/git_repos/orbital/thirdparty/font/Inter-Bold.ttf");
		SetupFromXYZ(xyzPath);
	}

	void Shutdown() override {
		assets.Unload();
		UnloadRenderTexture(ViewTexture);
	}

	void Show() override {
	}
	void ShowInChildWindow() {
		ImVec2 size = ImGui::GetContentRegionAvail();

		// Resize texture if needed
		if (size.x > 0 && size.y > 0 &&
			(ViewTexture.texture.width != (int)size.x ||
			 ViewTexture.texture.height != (int)size.y)) {
			if (ViewTexture.id > 0) UnloadRenderTexture(ViewTexture);
			ViewTexture = LoadRenderTexture((int)size.x, (int)size.y);
			 }

		Focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows);
		// Draw the texture in the space
		if (ViewTexture.texture.id > 0)
			rlImGuiImageRenderTextureFit(&ViewTexture, true);

		// Printing label on screen
		if (!distanceLabel.empty()) {
			ImVec2 childPos = ImGui::GetCursorScreenPos();         // Top-left of child
			ImVec2 childSize = ImGui::GetContentRegionAvail();     // Size of child
			// TODO: set bigger font
			ImGui::SetCursorScreenPos(ImVec2(childPos.x + 8, childPos.y + childSize.y - 24));
			ImGui::TextUnformatted(distanceLabel.c_str());
		}
		if (!dihedLabel.empty()) {
			ImVec2 childPos = ImGui::GetCursorScreenPos();         // Top-left of child
			ImVec2 childSize = ImGui::GetContentRegionAvail();     // Size of child
			float offsetY = distanceLabel.empty() ? 0.0f : 20.0f;
			ImGui::SetCursorScreenPos(ImVec2(childPos.x + 8, childPos.y + childSize.y - 24 - offsetY));
			ImGui::TextUnformatted(dihedLabel.c_str());
		}
	}

	void Update_labels() {
		if (showLabels) {
			for (size_t i = 0; i < atoms.size(); ++i) {
				const Atom& atom = atoms[i];
				Vector3 pos = { atom.x, atom.y + 0.4f, atom.z };
				// Apply rotation to match 3D rotation
				Vector3 shifted = Vector3Subtract(pos, com);
				shifted = Vector3RotateByQuaternion(shifted, rotation);
				Vector3 rotatedPos = Vector3Add(shifted, com);

				// Project to screen using texture dimensions!
				Vector2 screenPos = GetWorldToScreenEx(rotatedPos, Camera,
													   (float) ViewTexture.texture.width,
													   (float) ViewTexture.texture.height);
				// Optional offset
				screenPos.y -= 10.0f;
				/* TODO: may be make sure all the atome type in uppercase ? In that case
				 *	#include <algorithm> // for std::transform
				 *	#include <cctype>    // for std::toupper
				 *   std::string atomTypeUpper = atom.type;
				 *   std::transform(atomTypeUpper.begin(), atomTypeUpper.end(), atomTypeUpper.begin(),
				 *   [](unsigned char c) { return std::toupper(c); });
				 *   std::string label = atomTypeUpper + std::to_string(i);
				 */
				std::string label = atom.type + std::to_string(i);
				DrawTextEx(font, label.c_str(), screenPos, 16.0f, 1.0f, WHITE);
			}
		}

	}

	void Update_distance() {

		// TODO: clear further
		if (showDistance && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
			measurement.UpdateDistance(atoms, rotation, com, Camera, ViewTexture, distanceLabel);
		}
	}

	void UpdateDistanceLabel() {
		measurement.UpdateDisanceLabel(atoms, distanceLabel);
	}

	void Update_dihedral() {

		if (showDihedral && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
			measurement.UpdateDihedral(atoms, rotation, com, Camera, ViewTexture, dihedLabel);
		}
	}


	void Draw_traj() {
		if (!showEnergyPlot) return;
		ImGui::SetNextWindowSize(ImVec2(400, 400), ImGuiCond_Once);
		if (ImGui::Begin("Energy Convergence##EnergyWindow", &showEnergyPlot)) {
			if (!energies.empty()) {
				std::vector<float> energies_float(energies.begin(), energies.end());
				std::vector<float> x_values(energies.size());
				std::iota(x_values.begin(), x_values.end(), 0);

				// Automatically compute offset (e.g., -2623.8) by rounding min_energy down
				float min_energy = *std::min_element(energies_float.begin(), energies_float.end());
				float offset = std::floor(min_energy * 100.0f) / 100.0f; // round to 2 decimal places

				// Shift energies
				std::vector<float> shifted_energies;
				shifted_energies.reserve(energies.size());
				for (auto e: energies_float)
					shifted_energies.push_back(e - offset);

				// Compute Y limits with padding
				float min_e = *std::min_element(shifted_energies.begin(), shifted_energies.end());
				float max_e = *std::max_element(shifted_energies.begin(), shifted_energies.end());
				float padding = 0.1f * (max_e - min_e);

				// Prepare y-axis label
				std::string y_label = "Energy (Hartree)";
				if (std::abs(offset) > 1e-3f) {
					char buffer[64];
					snprintf(buffer, sizeof(buffer), "Energy (Hartree) - %.2f", offset);
					y_label = buffer;
				}

				// Draw plot
				// ImVec2 plotSize = ImGui::GetContentRegionAvail();
				if (ImPlot::BeginPlot("Energy vs Frame", ImVec2(-1, 300))) {
				// if (ImPlot::BeginPlot("Energy vs Frame", plotSize)) {
					ImPlot::SetupAxes("Frame Index", y_label.c_str());
					ImPlot::SetupAxisLimits(ImAxis_X1, 0, static_cast<float>(x_values.size() - 1), ImGuiCond_Always);
					ImPlot::SetupAxisLimits(ImAxis_Y1, min_e - padding, max_e + padding, ImGuiCond_Always);

					ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle);
					ImPlot::PlotLine("Energy", x_values.data(), shifted_energies.data(),
									 static_cast<int>(x_values.size()));

					// Highlight current frame
					if (currentFrame >= 0 && currentFrame < static_cast<int>(shifted_energies.size())) {
						float x = static_cast<float>(currentFrame);
						float y = shifted_energies[currentFrame];
						ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 6, ImVec4(1.0f, 0.0f, 0.0f, 0.7f), 2.0f,
												   ImVec4(1, 1, 1, 1)); // Red fill, white border

						ImPlot::PlotScatter("Current Frame", &x, &y, 1);
					}

					ImPlot::EndPlot();
				}

				ImGui::Separator();
				ImGui::Text("Frame: %d / %d", currentFrame + 1, (int) energies.size());
				ImGui::Text("Energy: %.6f Hartree", energies[currentFrame]);

				ImGui::SliderInt("Frame", &currentFrame, 0, static_cast<int>(energies.size()) - 1);
				if (currentFrame >= 0 && currentFrame < (int)frames.size()) {
					if (currentFrame != lastPlottedFrame) {
						atoms = frames[currentFrame];
						com = CenterOfMolecule(atoms);
						CalculateBonds(atoms, bonds, 0.5f);
						lastPlottedFrame = currentFrame;
					}
				} else {
					ImGui::Text("No energy data loaded.");
				}
			}
		}
		ImGui::End();
	}

	void Update() override {
       BeginTextureMode(ViewTexture);
        ClearBackground(BLACK);
		Vector3 forwardDir = Vector3Normalize(Vector3Subtract(Camera.target, Camera.position));
		Vector3 offsetUp = { 0.0f, -0.9f, 0.0f }; // Slight upward offset
		Vector3 lightDir = Vector3Normalize(Vector3Add(forwardDir, offsetUp));
		Vector3 camPos = Camera.position;

		SetShaderValue(assets.shinyShader, assets.locViewPos, &camPos, SHADER_UNIFORM_VEC3);
		SetShaderValue(assets.shinyShader, assets.locLightDir, &lightDir, SHADER_UNIFORM_VEC3);

		// 3D drawing starts here
		BeginMode3D(Camera);

       // Handle rotation - Use ImGui mouse position relative to the child window
       ImVec2 imguiMousePos = ImGui::GetMousePos();
       ImVec2 windowPos = ImGui::GetWindowPos();

       // Convert ImGui coordinates to local coordinates relative to the child window
       Vector2 mousePos = {
	       imguiMousePos.x - windowPos.x,
	       imguiMousePos.y - windowPos.y
       };

       // Check if mouse is within the child window bounds
       ImVec2 windowSize = ImGui::GetWindowSize();
       bool mouseInWindow = (mousePos.x >= 0 && mousePos.x <= windowSize.x &&
                             mousePos.y >= 0 && mousePos.y <= windowSize.y);
	   bool windowHovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);

		MouseRotation(lastMousePos, mousePos, rotationMode, isDragging, Focused, mouseInWindow, windowHovered, rotation);

       // Handle zoom - also check if mouse is in window and window is focused
		MouseZoom(mouseInWindow, Focused, windowHovered, Camera);
        // Apply rotation matrix
        Matrix transform = QuaternionToMatrix(rotation);
        rlPushMatrix();
        rlTranslatef(com.x, com.y, com.z);
        rlMultMatrixf(MatrixToFloat(transform));
        rlTranslatef(-com.x, -com.y, -com.z);

		// BallAndStickRender renderer(atomModel, bondModel, shinyShader, locBaseColor);
		BallAndStickRender renderer(assets.atomModel, assets.bondModel, assets.shinyShader, assets.locBaseColor);
		renderer.Draw(atoms, bonds);
		measurement.DrawDistance(atoms); // draw cylinder lines between points
		measurement.DrawDihedral(atoms); // draw cylinder lines between points

		// Create a separe class for drawing the axis
		// // === 1. Position the axis origin in front of the camera (near bottom-right corner) ===
		// Vector3 camDir = Vector3Normalize(Vector3Subtract(Camera.target, Camera.position));
		// Vector3 camRight = Vector3Normalize(Vector3CrossProduct(camDir, Camera.up));
		// Vector3 camUp = Vector3Normalize(Camera.up);
		//
		// // Offset from camera target
		// // Adjust these values to move the gizmo (smaller = closer to center, larger = corner)
		// float gizmoOffsetForward = 3.0f;
		// float gizmoOffsetRight = 1.5f;
		// float gizmoOffsetDown = 1.0f;
		//
		// // Final position = in front of target, to the right and down
		// Vector3 axisOrigin = Camera.target;
		// axisOrigin = Vector3Add(axisOrigin, Vector3Scale(camDir, gizmoOffsetForward));
		// axisOrigin = Vector3Add(axisOrigin, Vector3Scale(camRight, gizmoOffsetRight));
		// axisOrigin = Vector3Subtract(axisOrigin, Vector3Scale(camUp, gizmoOffsetDown));
		//
		// // === 2. Define axis directions and rotate them using the molecule's rotation ===
		// float axisLength = 1.5f;
		// Matrix rotMatrix = QuaternionToMatrix(rotation);
		//
		// Vector3 xDir = Vector3Transform((Vector3){axisLength, 0, 0}, rotMatrix);
		// Vector3 yDir = Vector3Transform((Vector3){0, axisLength, 0}, rotMatrix);
		// Vector3 zDir = Vector3Transform((Vector3){0, 0, axisLength}, rotMatrix);
		//
		// // === 3. Draw the axis lines ===
		// DrawLine3D(axisOrigin, Vector3Add(axisOrigin, xDir), RED);   // X
		// DrawLine3D(axisOrigin, Vector3Add(axisOrigin, yDir), GREEN); // Y
		// DrawLine3D(axisOrigin, Vector3Add(axisOrigin, zDir), BLUE);  // Z
		//
		// if (showDistance && selectedAtom1 != -1 && selectedAtom2 != -1) {
		// 	Vector3 pos1 = { atoms[selectedAtom1].x, atoms[selectedAtom1].y, atoms[selectedAtom1].z };
		// 	Vector3 pos2 = { atoms[selectedAtom2].x, atoms[selectedAtom2].y, atoms[selectedAtom2].z };
		// 	int segments = 30;
		// 	for (int i = 0; i < segments; i += 2) {
		// 		float t1 = (float)i / segments;
		// 		float t2 = (float)(i + 1) / segments;
		// 		Vector3 start = Vector3Lerp(pos1, pos2, t1);
		// 		Vector3 end = Vector3Lerp(pos1, pos2, t2);
		// 		// DrawLine3D(start, end, YELLOW);
		// 		DrawCylinderBetweenPoints(start, end, 0.05f, YELLOW);
		// 	}
		// }

        rlPopMatrix();
        EndMode3D();

		// === 3. Fixed axis gizmo (no zoom effect) ===
		// TODO: Apply shiny shader here also
		Camera3D axisCam = {0};
		axisCam.position = { 0.0f, 0.0f, 4.0f }; // Fixed camera
		axisCam.target   = { 0.0f, 0.0f, 0.0f };
		axisCam.up       = { 0.0f, 1.0f, 0.0f };
		axisCam.fovy     = 45.0f;
		axisCam.projection = CAMERA_PERSPECTIVE;

		BeginMode3D(axisCam);
		rlPushMatrix();
		rlTranslatef(-2.0f, -1.3f, 0.0f);  // Move axis to bottom-left corner of screen
		rlMultMatrixf(MatrixToFloat(QuaternionToMatrix(rotation))); // Synchronize with molecule rotation

		float axisLen = 0.3f;
		DrawLine3D({0, 0, 0}, {axisLen, 0, 0}, RED);
		DrawSphere({axisLen, 0, 0}, 0.05f, RED);

		DrawLine3D({0, 0, 0}, {0, axisLen, 0}, GREEN);
		DrawSphere({0, axisLen, 0}, 0.05f, GREEN);

		DrawLine3D({0, 0, 0}, {0, 0, axisLen}, BLUE);
		DrawSphere({0, 0, axisLen}, 0.05f, BLUE);

		rlPopMatrix();
		EndMode3D();

		Update_labels();
		DrawFPS(10, 10); // for testing
        EndTextureMode();
		Update_distance();
		Update_dihedral();
	}
};

void InitOrb(int ScreenWidth, int ScreenHeight) {
	// do not set the FLAG_WINDOW_HIGHDPI flag, that scales a low res framebuffer up to the native resolution.
	// use the native resolution and scale your geometry.
	SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
	InitWindow(ScreenWidth, ScreenHeight, "Visz");
	SetTargetFPS(60);
	rlImGuiSetup(true);
	ImPlot::CreateContext();
	ImGui::GetIO().ConfigWindowsMoveFromTitleBarOnly = true;
	ImGui::GetIO().IniFilename = "/Users/saikat/.visz/imgui.ini";
}

void ShutDownOrb(MolViewWindow &MolView) {   // TODO: Rename the MolViewWindow class
	ImPlot::DestroyContext();
	rlImGuiShutdown();
	MolView.Shutdown();
	CloseWindow(); // Close window and OpenGL context
}

void  DrawSidePanel(MolViewWindow& MolView, float& SidePanelWidth, float MinPanelWidth, float MaxPanelWidth) {

	ImGui::BeginChild("Side Panel", ImVec2(SidePanelWidth, 0.0f),
	                  ImGuiChildFlags_None,
	                  ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

	ImGui::Text("Tools");
	ImGui::Separator();
	if (ImGui::Button(MolView.rotationMode ? "Rotation (ON)" : "Rotation (OFF)", ImVec2(-1, 0))) {
		MolView.rotationMode = !MolView.rotationMode;
		// Stop any current dragging when mode changes
		MolView.isDragging = false;
	}
	if (ImGui::Button(MolView.showLabels ? "Label (ON)" : "Label (OFF)", ImVec2(-1, 0))) {
		MolView.showLabels = !MolView.showLabels;  // Toggle label rendering
	}
	if (ImGui::Button(MolView.showDistance ? "Distance (ON)" : "Distance (OFF)", ImVec2(-1, 0))) {
		MolView.showDistance = !MolView.showDistance;
		// MolView.selectedAtom1 = -1;
		// MolView.selectedAtom2 = -1;
		MolView.measurement.ResetDistance();
		MolView.distanceLabel.clear();
	}
	if (ImGui::Button(MolView.showDihedral ? "Dihedral (ON)" : "Dihedral (OFF)", ImVec2(-1, 0))) {
		MolView.showDihedral = !MolView.showDihedral;
		MolView.measurement.ResetDihedral();
		MolView.dihedLabel.clear();
	}

	if (ImGui::Button("Next", ImVec2(-1, 0))) {
		if (MolView.currentFrame < MolView.frames.size() - 1) {
			MolView.currentFrame++;
			MolView.atoms = MolView.frames[MolView.currentFrame];
			MolView.UpdateDistanceLabel();
		}
	}
	if (ImGui::Button("Prev", ImVec2(-1, 0))) {
		if (MolView.currentFrame > 0) {
			MolView.currentFrame--;
			MolView.atoms = MolView.frames[MolView.currentFrame];
			MolView.UpdateDistanceLabel();
		}
	}
	if (IsKeyPressed(KEY_N)) {
		if (MolView.currentFrame < MolView.frames.size() - 1) {
			MolView.currentFrame++;
			MolView.atoms = MolView.frames[MolView.currentFrame];
			MolView.UpdateDistanceLabel();
		}
	}
	// Keyboard shortcut for Prev (P key)
	if (IsKeyPressed(KEY_P)) {
		if (MolView.currentFrame > 0) {
			MolView.currentFrame--;
			MolView.atoms = MolView.frames[MolView.currentFrame];
			MolView.UpdateDistanceLabel();
		}
	}

	if (ImGui::Button(MolView.showEnergyPlot ? "Energy (ON)" : "Energy (OFF)", ImVec2(-1, 0))) {
		MolView.showEnergyPlot = !MolView.showEnergyPlot;
		// MolView.Draw_traj();
	}

	// if (ImGui::Button("Measure Angle", ImVec2(-1, 0))) {
	// 	// Logic
	// }
	ImGui::EndChild();
}


void DrawMainWindow(MolViewWindow& MolView, float& SidePanelWidth) {

	ImGuiViewport *viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(viewport->WorkPos);
	ImGui::SetNextWindowSize(viewport->WorkSize);


	if (ImGui::Begin("Main Window", nullptr,
	                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBringToFrontOnFocus |
	                 ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize)) {

		ImVec2 windowSize = ImGui::GetContentRegionAvail();
		// Clamp panel width to reasonable bounds
		float MinPanelWidth = 150.0f;
		float MaxPanelWidth = windowSize.x - 200.0f; // Leave at least 200px for 3D view
		if (SidePanelWidth < MinPanelWidth) SidePanelWidth = MinPanelWidth;
		if (SidePanelWidth > MaxPanelWidth) SidePanelWidth = MaxPanelWidth;

		DrawSidePanel(MolView, SidePanelWidth, MinPanelWidth, MaxPanelWidth);


		// --- Resizable Splitter ---
		ImGui::SameLine(0, 0); // No spacing
		// Create an invisible button for the splitter
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.5f, 0.5f, 0.5f, 0.1f)); // Slightly visible
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.7f, 0.7f, 0.7f, 0.8f));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.6f, 0.6f, 0.6f, 0.5f));

		bool splitter_active = ImGui::Button("##splitter", ImVec2(0.0f, -1));

		// Check if we're hovering or dragging the splitter
		if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
			ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
		}

		if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
			// Update panel width based on mouse movement
			SidePanelWidth += ImGui::GetIO().MouseDelta.x;
			// Apply bounds immediately during dragging
			if (SidePanelWidth < MinPanelWidth) SidePanelWidth = MinPanelWidth;
			if (SidePanelWidth > MaxPanelWidth) SidePanelWidth = MaxPanelWidth;
		}

		ImGui::PopStyleColor(3);

		// --- Right 3D View Panel ---
		ImGui::SameLine(0, 0); // No spacing
		float remaining_width = windowSize.x - SidePanelWidth - 8.0f; // Account for splitter width
		ImGui::BeginChild("3D View", ImVec2(remaining_width, 0.0f),
						  ImGuiChildFlags_None,
						  ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

		if (MolView.Open) {
			MolView.ShowInChildWindow();
			MolView.Update();
		}
		ImGui::EndChild();
	}
	ImGui::End();
}



int main(int argc, char* argv[]) {
	// Load the xyz file
	std::string moleculeFile;
	if (argc > 1) {
		moleculeFile = argv[1];  // take the first command line argument
	} else {
		moleculeFile = "/Users/saikat/git_repos/orbital/trj.xyz";
	}
	// Initialization
	//--------------------------------------------------------------------------------------
	SetTraceLogLevel(LOG_WARNING); // print only warnings at the console
	int ScreenWidth = 1200;
	int ScreenHeight = 700;
	InitOrb(ScreenWidth, ScreenHeight);

	MolViewWindow MolView(moleculeFile);
	MolView.Setup();
	MolView.Open = true;

	static float sidePanelWidth = 250.0f;

	while (!WindowShouldClose() && !Quit) { // Detect window close button or ESC key
		BeginDrawing();
		ClearBackground(DARKGRAY);

		rlImGuiBegin();
		DoMainMenu(); // Menu items for the upper bar

		DrawMainWindow(MolView, sidePanelWidth);

		MolView.Draw_traj();
		rlImGuiEnd();
		EndDrawing();
	}

	ShutDownOrb(MolView);

	return 0;
}


