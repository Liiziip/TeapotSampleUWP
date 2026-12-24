# D3D Teapot

A compact UWP demo recreating the classic DirectX **SphereMap** and **CubeMap** samples with Direct3D 11.

## Features

- **SphereMap mode** — a rotating teapot reflects a dynamic 1024×1024 sphere environment map, regenerated every frame from the lobby skybox.
- **CubeMap mode** — the teapot stands still while a small airplane circles overhead; reflections use a dynamically rendered 256×256×6 cube map that includes the airplane.
- **Mode switch** — use the white **Airplane** checkbox below the FPS text to toggle between SphereMap and CubeMap.
- **Arcball camera** — drag with the mouse or touch to rotate the view around the scene.
- **HUD** — displays FPS, resolution, and graphics adapter information.
- **Self-contained assets** — models and textures are packed into a single binary file for fast startup.

## Controls

| Input | Action |
|---|---|
| Click **Airplane** checkbox | Toggle SphereMap / CubeMap mode |
| Drag | Rotate the camera |

<img width="600" height="400" alt="Screenshot 2026-12-24 182317" src="https://github.com/user-attachments/assets/162ee308-8319-4429-946e-b9c5259b8bea" />
