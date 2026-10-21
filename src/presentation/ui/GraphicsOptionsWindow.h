#pragma once

// In-game graphics options, opened from the "Graphics" entry of the System
// menu. Each change applies on the next frame and is saved to ptReg.rgx.
namespace Priston::Ui::GraphicsOptions
{
bool IsOpen();
void Open();
void Close();
// Frame update: hover state from the real (unmapped) cursor.
void Main();
// Panel and System menu entry; call between BeginScene and EndScene.
void Draw();
// Labels and values; call after EndScene.
void DrawLabels();
// True when the click was consumed (the window is modal while open).
bool LButtonDown();
bool RButtonDown();
// True when the window or the System menu entry is under the cursor.
bool BlocksWorldInput();
}
