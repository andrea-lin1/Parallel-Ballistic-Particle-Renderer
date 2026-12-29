#pragma once

// Integrate one particle using the ballistic update used by the scene.
inline void integrateParticle(float& px, float& py, float& pz,
                              float vx, float& vy, float vz,
                              float dt, float gravity) {
    px = px + vx * dt + 0.0f;
    py = py + vy * dt + (-0.5f * gravity * dt * dt);
    pz = pz + vz * dt + 0.0f;
    vy -= gravity * dt;
}
