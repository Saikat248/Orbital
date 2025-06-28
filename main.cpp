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


bool Quit = false;
// bool ImGuiDemoOpen = false;

class DocumentWindow {
public:
	bool Open = false;
	RenderTexture ViewTexture;
	virtual void Setup() = 0;
	virtual void Shutdown() = 0;
	virtual void Show() = 0;
	virtual void Update() = 0;
	bool Focused = false;
	Rectangle ContentRect = { 0 };
};

class MolViewWindow : public DocumentWindow {
public:
	MolViewWindow(const std::string& filepath) : xyzPath(filepath) {}
	std::string xyzPath;
	Camera3D Camera = {0};
	Vector2 lastMousePos = {0};
	bool isDragging = false;
	Quaternion rotation = QuaternionIdentity();
	Mesh sphereMesh = GenMeshSphere(0.2f, 16, 16);
	Model atomModel = LoadModelFromMesh(sphereMesh);
	const float ZoomSpeed = 1.0f;
	const float sensitivity = 4.0f;
	// std::vector<Atom> atoms = loadXYZ("/Users/saikat/git_repos/raylib/bigmol.xyz");
	std::vector<Atom> atoms = loadXYZ(xyzPath);
	Vector3 com = CenterOfMolecule(atoms);
	std::vector<Bond> bonds;

	bool rotationMode = true;
	bool showLabels = false;
	Font font = GetFontDefault();

	bool showDistance = false;
	int selectedAtom1 = -1;
	int selectedAtom2 = -1;
	std::string distanceLabel = "";

	bool showDihedral = false;
	std::string dihedLabel = "";
	int selectedAtoms[4] = {-1, -1, -1, -1};
	int numSelected = 0;

	void Setup() override
	{
		CalculateBonds(atoms, bonds, 1.7f);  // populate bonds based on distance
		Camera.fovy = 45;
		Camera.position =  (Vector3){ 0.0f, 0.0f, 20.0f };
		Camera.up = (Vector3){ 0.0f, 1.0f, 0.0f };
		Camera.target = com; // (Vector3){ 0.0f, 0.0f, 0.0f };
		Camera.projection = CAMERA_PERSPECTIVE;
		ViewTexture = LoadRenderTexture(400, 400); // Initial placeholder size
		font = LoadFont("/Users/saikat/git_repos/orbital/thirdparty/font/Inter-Bold.ttf");
	}

	void Shutdown() override {
		UnloadRenderTexture(ViewTexture);
		UnloadModel(atomModel);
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
				Vector3 pos = { atom.x, atom.y + 0.5f, atom.z };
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
		if (showDistance && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
			ImVec2 imguiMousePos = ImGui::GetMousePos();
			ImVec2 windowPos = ImGui::GetWindowPos();
			// Convert ImGui coordinates to local coordinates relative to the child window
			Vector2 mousePos = {
				imguiMousePos.x - windowPos.x,
				imguiMousePos.y - windowPos.y
			};
			// Find the closest atom to mouse click
			float closestDist = 1e6f;
			int closestAtomIndex = -1;
			for (size_t i = 0; i < atoms.size(); ++i) {
				Vector3 pos = {atoms[i].x, atoms[i].y, atoms[i].z};

				// Apply rotation to atom position like in draw
				Vector3 shifted = Vector3Subtract(pos, com);
				shifted = Vector3RotateByQuaternion(shifted, rotation);
				Vector3 rotatedPos = Vector3Add(shifted, com);

				Vector2 screenPos = GetWorldToScreenEx(rotatedPos, Camera,
					(float)ViewTexture.texture.width, (float)ViewTexture.texture.height);

				float dist = Vector2Distance(mousePos, screenPos);
				if (dist < 10.0f && dist < closestDist) {  // threshold 10 pixels
					closestDist = dist;
					closestAtomIndex = (int)i;
				}
			}

			if (closestAtomIndex != -1) {

				if (selectedAtom1 == -1) {
					selectedAtom1 = closestAtomIndex;
					std::cout << "Selected atom 1: " << selectedAtom1 << std::endl;
				} else if (selectedAtom2 == -1) {
					selectedAtom2 = closestAtomIndex;
					std::cout << "Selected atom 2: " << selectedAtom2 << std::endl;

					// Calculate 3D distance
					const Atom& a1 = atoms[selectedAtom1];
					const Atom& a2 = atoms[selectedAtom2];
					float dist3d = CalculateDistance(a1, a2);
					std::cout << "Distance between atoms: " << dist3d << std::endl;
					std::ostringstream oss;
					oss << "Distance: " << std::fixed << std::setprecision(5) << dist3d << " Å";
					distanceLabel = oss.str();

					// Don't reset now
					// selectedAtom1 = -1;
					// selectedAtom2 = -1;
				}
			}
		}
	}

	void Update_dihedral() {
		if (showDihedral && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
			ImVec2 imguiMousePos = ImGui::GetMousePos();
			ImVec2 windowPos = ImGui::GetWindowPos();
			Vector2 mousePos = {
				imguiMousePos.x - windowPos.x,
				imguiMousePos.y - windowPos.y
			};

			float closestDist = 1e6f;
			int closestAtomIndex = -1;

			for (size_t i = 0; i < atoms.size(); ++i) {
				Vector3 pos = {atoms[i].x, atoms[i].y, atoms[i].z};
				Vector3 shifted = Vector3Subtract(pos, com);
				shifted = Vector3RotateByQuaternion(shifted, rotation);
				Vector3 rotatedPos = Vector3Add(shifted, com);

				Vector2 screenPos = GetWorldToScreenEx(rotatedPos, Camera,
				                                       (float) ViewTexture.texture.width,
				                                       (float) ViewTexture.texture.height);

				float dist = Vector2Distance(mousePos, screenPos);
				if (dist < 10.0f && dist < closestDist) {
					closestDist = dist;
					closestAtomIndex = static_cast<int>(i);
				}
			}

			if (closestAtomIndex != -1) {
				if (numSelected < 4) {
					selectedAtoms[numSelected++] = closestAtomIndex;
					std::cout << "Selected atom " << numSelected << ": " << closestAtomIndex << std::endl;
				}

				if (numSelected == 4) {
					const Atom &A = atoms[selectedAtoms[0]];
					const Atom &B = atoms[selectedAtoms[1]];
					const Atom &C = atoms[selectedAtoms[2]];
					const Atom &D = atoms[selectedAtoms[3]];

					float angle = CalculateDihedralAngle(A, B, C, D);
					std::ostringstream oss_dihed;
					oss_dihed << "Dihedral Angle: " << std::fixed << std::setprecision(2) << angle << "°";
					dihedLabel = oss_dihed.str();
					std::cout << dihedLabel << std::endl; // remove
				}
			}
		}
	}


	void Update() override {
       BeginTextureMode(ViewTexture);
        ClearBackground(BLACK);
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

       if (rotationMode && IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && mouseInWindow && (Focused || windowHovered)) {
	       isDragging = true;
	       lastMousePos = mousePos;
       } else if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) {
	       isDragging = false;
       }

       if (isDragging && mouseInWindow) {
	       // Use a simpler, more stable rotation method
	       Vector2 mouseDelta = {mousePos.x - lastMousePos.x, mousePos.y - lastMousePos.y};

	       // Only rotate if there's significant movement
	       if (Vector2Length(mouseDelta) > 0.5f) {
		       // Convert mouse movement to rotation angles
		       float rotationX = mouseDelta.y * sensitivity * 0.01f;
		       // Vertical mouse movement -> rotation around X axis
		       float rotationY = mouseDelta.x * sensitivity * 0.01f;
		       // Horizontal mouse movement -> rotation around Y axis

		       // Create rotation quaternions for each axis
		       Quaternion qx = QuaternionFromAxisAngle((Vector3){1, 0, 0}, rotationX);
		       Quaternion qy = QuaternionFromAxisAngle((Vector3){0, 1, 0}, rotationY);

		       // Combine rotations
		       Quaternion deltaRotation = QuaternionMultiply(qx, qy);
		       rotation = QuaternionMultiply(deltaRotation, rotation);
		       rotation = QuaternionNormalize(rotation);
	       }
	       lastMousePos = mousePos;
       }

       // Handle zoom - also check if mouse is in window and window is focused
       float minZoom = 2.0f; // Minimum distance from target
       float maxZoom = 50.0f; // Maximum distance from target
       float wheelMove = GetMouseWheelMove();
       if (wheelMove != 0.0f && mouseInWindow && (Focused || windowHovered)) {
	       Vector3 direction = Vector3Subtract(Camera.position, Camera.target);
	       float distance = Vector3Length(direction);
	       direction = Vector3Normalize(direction);
	       // Calculate proposed new distance
	       float newDistance = distance - wheelMove * ZoomSpeed;
	       // Clamp the distance
	       newDistance = Clamp(newDistance, minZoom, maxZoom);
	       Camera.position = Vector3Add(Camera.target, Vector3Scale(direction, newDistance));
       }
        // Apply rotation matrix
        Matrix transform = QuaternionToMatrix(rotation);
        rlPushMatrix();
        rlTranslatef(com.x, com.y, com.z);
        rlMultMatrixf(MatrixToFloat(transform));
        rlTranslatef(-com.x, -com.y, -com.z);

        for (const Atom& atom : atoms) {
            Vector3 pos = { atom.x, atom.y, atom.z };
            atomModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].color = GetColorForAtom(atom.type);
            DrawModelEx(atomModel, pos, { 0, 1, 0 }, 0.0f, { 1, 1, 1 }, WHITE);
        }

        for (const Bond& bond : bonds) {
            Vector3 pos1 = { atoms[bond.atom1].x, atoms[bond.atom1].y, atoms[bond.atom1].z };
            Vector3 pos2 = { atoms[bond.atom2].x, atoms[bond.atom2].y, atoms[bond.atom2].z };
            DrawCylinderBetweenPoints(pos1, pos2, 0.05f, GRAY);
        }

		if (showDistance && selectedAtom1 != -1 && selectedAtom2 != -1) {
			Vector3 pos1 = { atoms[selectedAtom1].x, atoms[selectedAtom1].y, atoms[selectedAtom1].z };
			Vector3 pos2 = { atoms[selectedAtom2].x, atoms[selectedAtom2].y, atoms[selectedAtom2].z };
			int segments = 30;
			for (int i = 0; i < segments; i += 2) {
				float t1 = (float)i / segments;
				float t2 = (float)(i + 1) / segments;
				Vector3 start = Vector3Lerp(pos1, pos2, t1);
				Vector3 end = Vector3Lerp(pos1, pos2, t2);
				// DrawLine3D(start, end, YELLOW);
				DrawCylinderBetweenPoints(start, end, 0.05f, YELLOW);
			}
		}

		if (showDihedral && numSelected > 1) {
			Vector3 pos[4];
			for (int i = 0; i < 4; ++i) {
				int idx = selectedAtoms[i];
				Vector3 p = { atoms[idx].x, atoms[idx].y, atoms[idx].z };
				pos[i] =  p; //Vector3Add(shifted, com);
			}

			// Draw dotted cylinders between A-B, B-C, and C-D
			int segments = 30;
			for (int i = 0; i < numSelected - 1; ++i) { // Draw between pos[i] and pos[i+1]
				for (int j = 0; j < segments; j += 2) {
					float t1 = (float)j / segments;
					float t2 = (float)(j + 1) / segments;
					Vector3 start = Vector3Lerp(pos[i], pos[i + 1], t1);
					Vector3 end = Vector3Lerp(pos[i], pos[i + 1], t2);
					DrawCylinderBetweenPoints(start, end, 0.08f, YELLOW);
				}
			}
		}

        rlPopMatrix();
        EndMode3D();
		Update_labels();
		DrawFPS(10, 10); // for testing
        EndTextureMode();
		Update_distance();
		Update_dihedral();
	}
};



int main(int argc, char* argv[]) {

	// Initialization
	//--------------------------------------------------------------------------------------
	int screenWidth = 1200;
	int screenHeight = 700;

    // do not set the FLAG_WINDOW_HIGHDPI flag, that scales a low res framebuffer up to the native resolution.
	// use the native resolution and scale your geometry.
	SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
	InitWindow(screenWidth, screenHeight, "raylib-Extras [ImGui] example - Editor Example");
	SetTargetFPS(60);
	rlImGuiSetup(true);
	ImGui::GetIO().ConfigWindowsMoveFromTitleBarOnly = true;
	MolViewWindow MolView("/Users/saikat/git_repos/raylib/bigmol.xyz");
	MolView.Setup();
	MolView.Open = true;

	static float sidePanelWidth = 250.0f;
	static bool isDragging = false;

	while (!WindowShouldClose() && !Quit) { // Detect window close button or ESC key
		BeginDrawing();
		ClearBackground(DARKGRAY);

		rlImGuiBegin();
		DoMainMenu();
		// Demo Window
	   //  bool open = true;
		// ImGui::ShowDemoWindow(&open);

		// Full-screen window with no decorations
		ImGuiViewport *viewport = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(viewport->WorkPos);
		ImGui::SetNextWindowSize(viewport->WorkSize);
		// ImGui::SetNextWindowViewport(viewport->ID);
		if (ImGui::Begin("Main Window", nullptr,
		                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBringToFrontOnFocus |
		                 ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize)) {
			ImVec2 windowSize = ImGui::GetContentRegionAvail();

			// Clamp panel width to reasonable bounds
			float minPanelWidth = 150.0f;
			float maxPanelWidth = windowSize.x - 200.0f; // Leave at least 200px for 3D view
			if (sidePanelWidth < minPanelWidth) sidePanelWidth = minPanelWidth;
			if (sidePanelWidth > maxPanelWidth) sidePanelWidth = maxPanelWidth;

			// --- Left Side Panel ---
			ImGui::BeginChild("Side Panel", ImVec2(sidePanelWidth, 0.0f),
			                  ImGuiChildFlags_None,
			                  ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

			ImGui::Text("Molecule Tools");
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
				MolView.selectedAtom1 = -1;
				MolView.selectedAtom2 = -1;
				MolView.distanceLabel.clear();
			}
			if (ImGui::Button(MolView.showDihedral ? "Dihedral (ON)" : "Dihedral (OFF)", ImVec2(-1, 0))) {
				MolView.showDihedral = !MolView.showDihedral;
				std::fill(std::begin(MolView.selectedAtoms), std::end(MolView.selectedAtoms), -1);
				MolView.numSelected = 0;
				MolView.dihedLabel.clear();
			}
			if (ImGui::Button("Add Bond", ImVec2(-1, 0))) {
				// Bond logic
			}
			if (ImGui::Button("Measure Angle", ImVec2(-1, 0))) {
				// Measure logic
			}
			ImGui::EndChild();

			// --- Resizable Splitter ---
			ImGui::SameLine(0, 0); // No spacing

			// Create an invisible button for the splitter
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.5f, 0.5f, 0.5f, 0.1f)); // Slightly visible
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.7f, 0.7f, 0.7f, 0.8f));
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.6f, 0.6f, 0.6f, 0.5f));

			bool splitter_active = ImGui::Button("##splitter", ImVec2(8.0f, -1));

			// Check if we're hovering or dragging the splitter
			if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
			}

			if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
				// Update panel width based on mouse movement
				sidePanelWidth += ImGui::GetIO().MouseDelta.x;
				// Apply bounds immediately during dragging
				if (sidePanelWidth < minPanelWidth) sidePanelWidth = minPanelWidth;
				if (sidePanelWidth > maxPanelWidth) sidePanelWidth = maxPanelWidth;
			}

			ImGui::PopStyleColor(3);

			ImGui::SameLine();

			// --- Right 3D View Panel ---
			float remaining_width = windowSize.x - sidePanelWidth - 8.0f; // Account for splitter width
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
		rlImGuiEnd();
		EndDrawing();
	}
	rlImGuiShutdown();

	MolView.Shutdown();
	CloseWindow(); // Close window and OpenGL context

	return 0;
}


