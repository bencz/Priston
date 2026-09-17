#pragma once

// Legacy entry point retained during domain migration. Called by PlayD3D after
// simulation and camera preparation; also performs existing game-state writes.
void smPlayD3D(int x, int y, int z, int ax, int ay, int az);
