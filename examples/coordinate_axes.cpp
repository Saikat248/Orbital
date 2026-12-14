
#include "raylib.h"
#include "rlgl.h"
#include "raymath.h"


// Saikat: this code for checking 3d axis drawing for the 

int main(){

	// set screenwidth and height

	const int screenwidth = 800;
	const int screenheight = 800;
	InitWindow(screenwidth, screenheight, "3D Axis");
	SetTargetFPS(60);

	// set Camera
	Camera3D camera 	= {0};
	camera.position 	= (Vector3){10.0f, 10.0f, 10.0f};
	camera.target   	= (Vector3){0.0f, 0.0f, 0.0f};
	camera.up       	= (Vector3){0.0f, 1.0f, 0.0f};
	camera.fovy			= 45.0f;
	camera.projection   = CAMERA_PERSPECTIVE;


	// camera rotation 
	Vector2 mousePosition = {0};
	Vector2 lastmousePosition = {0};

	float cameraAngleX = 45.0f;
	float cameraAngleY = 45.0f;
	float cameraDistance = 17.32f; // sqrt(10^2 + 10^2 + 10^2)


	// Main loop
	while (!WindowShouldClose()) {

		// handel mouse rotation
		mousePosition = GetMousePosition();
		
		if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
			Vector2 mouseDelta = {mousePosition.x - lastmousePosition.x, mousePosition.y - lastmousePosition.y};

			cameraAngleX -= mouseDelta.y * 0.3f;
			cameraAngleX -= mouseDelta.y * 0.3f;
			
			// Clamp vertical rotation to avoid gimble lock
			if (cameraAngleX >  89.0f) cameraAngleX = 89.0f;
			if (cameraAngleX > -89.0f) cameraAngleX = -89.0f;
		}
		
		lastmousePosition = mousePosition;
		
		// handel mouse wheel for zoom
		float wheel     = GetMouseWheelMove();
		cameraDistance -= wheel;
		if (cameraDistance < 5.0f) cameraDistance = 5.0f;
		if (cameraDistance > 50.0f) cameraDistance = 50.0f;
	
		// update camera posotion based on the angle 

		float angleXRad = cameraAngleX * DEG2RAD;	
		float angleYRad = cameraAngleY * DEG2RAD;	

        camera.position.x = cameraDistance * cosf(angleXRad) * cosf(angleYRad);
        camera.position.y = cameraDistance * sinf(angleXRad);
        camera.position.z = cameraDistance * cosf(angleXRad) * sinf(angleYRad);

		// Drawing
		BeginDrawing();
		ClearBackground(BLACK);
		BeginMode3D(camera);
		
		
		// Draw X-axis 
		DrawLine3D((Vector3){ 0.0f, 0.0f, 0.0f }, (Vector3){ 5.0f, 0.0f, 0.0f }, RED);
        DrawSphere((Vector3){ 5.0f, 0.0f, 0.0f }, 0.1f, RED);

		// Draw Y-axis 
		DrawLine3D((Vector3){ 0.0f, 0.0f, 0.0f }, (Vector3){ 0.0f, 5.0f, 0.0f }, GREEN);
        DrawSphere((Vector3){ 0.0f, 5.0f, 0.0f }, 0.1f, GREEN);

		// Draw Z-axis 
		DrawLine3D((Vector3){ 0.0f, 0.0f, 0.0f }, (Vector3){ 0.0f, 0.0f, 5.0f }, BLUE);
        DrawSphere((Vector3){ 0.0f, 0.0f, 5.0f }, 0.1f, BLUE);

		EndMode3D();
		EndDrawing();

	}

	CloseWindow();
	return 0;
}
