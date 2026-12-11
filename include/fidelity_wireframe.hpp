#pragma once
// fidelity_wireframe.hpp — C++23 Godot-oriented wireframe → high-fidelity mesh pipeline
// Compatible with Godot 4.x GDExtension / ArrayMesh / Curve3D workflows.

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace fidelity {

// ---------------------------------------------------------------------------
// Geometry primitives matching the analyzer JSON schema
// ---------------------------------------------------------------------------
struct Vec2 {
    double x = 0.0;
    double y = 0.0;
};

struct Vec3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

// One cubic Bézier segment: P0 (on-curve), P1 (left handle), P2 (right handle), P3 (on-curve)
using BezierSegment = std::array<Vec2, 4>;

struct Contour {
    std::vector<BezierSegment> segments;
};

struct AnalyzerResult {
    int image_w = 0;
    int image_h = 0;
    std::vector<Contour> contours;          // preferred
    std::vector<std::vector<Vec2>> polylines; // fallback if no Beziers
};

// ---------------------------------------------------------------------------
// Search-space parameters (mirrors the Python pipeline)
// ---------------------------------------------------------------------------
struct SearchParams {
    int canny_t1           = 30;
    int canny_t2           = 90;
    double rdp_epsilon     = 1.0;
    int gaussian_kernel    = 5;
    int curve_resolution_u = 32;   // tessellation density
    double bevel_depth     = 0.001; // tube radius
};

struct RankedResult {
    double score = 0.0;
    SearchParams params;
    std::string mesh_path; // output .obj or .glb path
};

// ---------------------------------------------------------------------------
// Core API
// ---------------------------------------------------------------------------

/// Load analyzer JSON produced by RobLe3/cc-blender-skill wireframe_analyzer.py
[[nodiscard]] AnalyzerResult load_analyzer_json(std::string_view path);

/// Tessellate a cubic Bézier into `resolution` points (de Casteljau)
[[nodiscard]] std::vector<Vec3> tessellate_bezier(const BezierSegment& seg,
                                                  int resolution,
                                                  double y = 0.0);

/// Build a tube mesh (triangle list) along a polyline.
/// Returns interleaved positions + normals suitable for Godot ArrayMesh.
struct TubeMesh {
    std::vector<Vec3> positions;
    std::vector<Vec3> normals;
    std::vector<std::uint32_t> indices;
};

[[nodiscard]] TubeMesh build_tube_mesh(const std::vector<Vec3>& centerline,
                                       double radius,
                                       int radial_segments = 8);

/// Convert AnalyzerResult → one or more TubeMeshes (one per contour)
[[nodiscard]] std::vector<TubeMesh> build_meshes_from_analyzer(
    const AnalyzerResult& ar,
    const SearchParams& params);

/// Write Wavefront OBJ (Godot imports this cleanly as ArrayMesh)
void write_obj(std::string_view path, const std::vector<TubeMesh>& meshes);

/// Write a minimal Godot 4 .tscn that instantiates MeshInstance3D nodes
void write_godot_tscn(std::string_view path,
                      std::string_view mesh_resource_path,
                      const SearchParams& params);

/// Simple fidelity score (vertex count + contour count proxy)
[[nodiscard]] double score_meshes(const std::vector<TubeMesh>& meshes,
                                  const AnalyzerResult& ar);

/// Exhaustive Cartesian search over a discrete space (CPU-only, no MCP)
[[nodiscard]] std::vector<RankedResult> run_parameter_search(
    std::string_view analyzer_json_path,
    std::string_view output_dir,
    int top_k = 5);

} // namespace fidelity
