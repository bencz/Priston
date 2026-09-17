#pragma once

// Compatibility entry points: both HUD paths still own their original Flip
// and disconnect/quit side effects. Call only after world/effect composition.
int RestoreInterfaceTexture();
int DrawGameState();
void VirtualDrawGameState();
