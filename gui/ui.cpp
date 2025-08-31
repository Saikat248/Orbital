//
// Created by Saikat Roy on 29/08/25.
//

#include <algorithm>
#include "ui.h"
#include "raylib.h"
#include "imgui.h"


// TODO :  Setup this file after I move the MolViewWindow to a different file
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

	if (ImGui::Button("Measure Angle", ImVec2(-1, 0))) {
		// Logic
	}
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

		bool splitter_active = ImGui::Button("##splitter", ImVec2(8.0f, -1));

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
