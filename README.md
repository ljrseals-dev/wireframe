# Godot Fidelity Wireframe (C++23)

**Wireframe → high-fidelity 3D character pipeline for Godot 4.x**, written in modern C++23.

Consumes the Bézier JSON produced by [RobLe3/cc-blender-skill](https://github.com/RobLe3/cc-blender-skill) `wireframe_analyzer.py` and generates:

- **Wavefront OBJ** meshes (tube extrusions of every contour)
- **Godot 4 `.tscn`** scenes ready to drop into a project
- Optional **GDExtension** node (`FidelityWireframe`) that rebuilds meshes at runtime

This is the Godot-native counterpart of the Python/Blender Brute-Genius pipeline. Parameter search is performed entirely on CPU over the mesh-generation axes (`curve_resolution_u`, `bevel_depth`); edge-detection parameters remain upstream in the analyzer.

## Architecture

```
wireframe.png
      │
      ▼
wireframe_analyzer.py   (Python / OpenCV – unchanged)
      │
      ▼
analyzer.json  ──────────►  fidelity_wireframe (C++23)
                              ├─ tessellate cubic Béziers
                              ├─ parallel-transport tube mesh
                              ├─ score (vertex + contour proxy)
                              └─ emit .obj + .tscn
                                      │
                                      ▼
                               Godot 4 ArrayMesh / MeshInstance3D
```

## Build (standalone CLI)

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/fidelity_wireframe path/to/analyzer.json ./out
```

Requires a C++23 compiler (GCC ≥ 13, Clang ≥ 16, MSVC 19.3x).

## Build (GDExtension)

```bash
git clone https://github.com/godotengine/godot-cpp -b 4.3
cmake -B build -DBUILD_GDEXTENSION=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Copy the resulting shared library and a `.gdextension` file into `res://addons/fidelity_wireframe/`.

## Usage

1. Run the Python analyzer (or reuse an existing JSON from the Blender pipeline):
   ```bash
   python wireframe_analyzer.py character.png character.json
   ```
2. Feed the JSON to this tool:
   ```bash
   ./fidelity_wireframe character.json ./godot_out
   ```
3. In Godot: copy the generated `.obj` / `.tscn` into the project. Godot will import the OBJ as an `ArrayMesh`.

## Search space (mesh stage)

| Parameter            | Values           | Effect                     |
|----------------------|------------------|----------------------------|
| `curve_resolution_u` | 16, 32, 64       | Bézier tessellation density|
| `bevel_depth`        | 0.0005 … 0.002   | Tube radius (wire thickness)|

Edge-detection parameters (`canny_*`, `rdp_epsilon`, `gaussian_kernel`) are already baked into the input JSON; sweep them with the original Python pipeline if needed.

## Relation to ljrseals-dev stack

Designed to feed deterministic character assets into the same offline ecosystem:

- [game-engine-docs](https://github.com/ljrseals-dev/game-engine-docs) – C++20/23 engine foundation
- [redesigned-fiesta](https://github.com/ljrseals-dev/redesigned-fiesta) – Brute Genius (cost-gated enumeration; this C++ tool is the local scorer)
- PIXEL-DSP / ParallaxForge foreground silhouette laws

## License

MIT
