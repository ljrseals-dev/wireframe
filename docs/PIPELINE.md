# Pipeline Notes

## Why C++23 + Godot?

- Deterministic mesh generation that matches the offline philosophy of `ljrseals-dev/game-engine-docs`.
- Zero Python runtime dependency once the analyzer JSON exists.
- Direct `ArrayMesh` / `MeshInstance3D` construction via GDExtension when desired.
- Same scoring axes as the original Brute-Genius Python orchestrator, so parameter rankings remain comparable.

## Data contract

Input JSON must contain at least:

```json
{
  "bezier_curves": [
    [ [[x,y],[x,y],[x,y],[x,y]], ... ],   // one contour = list of cubic segments
    ...
  ]
}
```

(The exact nesting produced by `wireframe_analyzer.py` is accepted; the parser is deliberately tolerant.)

## Output

- `cXXXX.obj` – Wavefront mesh, one object per contour
- `cXXXX.tscn` – Godot 4 scene referencing the OBJ (or an ArrayMesh resource)

Import either into a Godot 4.2+ project; the engine will create the corresponding `ArrayMesh` resource automatically.
