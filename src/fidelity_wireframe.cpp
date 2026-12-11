// fidelity_wireframe.cpp — C++23 implementation
#include "fidelity_wireframe.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <numeric>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;
namespace fidelity {

// ---------------------------------------------------------------------------
// Minimal JSON helpers (no external dependency for the core path)
// ---------------------------------------------------------------------------
namespace {

std::string read_file(std::string_view path) {
    std::ifstream in{std::string(path)};
    if (!in) throw std::runtime_error("Cannot open " + std::string(path));
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// Extremely lightweight extractor for the specific analyzer schema.
// Looks for "bezier_curves" arrays of [ [x,y], ... ] control points.
AnalyzerResult parse_analyzer_json(const std::string& text) {
    AnalyzerResult ar;

    // crude width/height
    auto find_int = [&](std::string_view key) -> int {
        auto pos = text.find(key);
        if (pos == std::string::npos) return 0;
        pos = text.find(':', pos);
        if (pos == std::string::npos) return 0;
        return std::stoi(text.substr(pos + 1));
    };
    ar.image_w = find_int("\"image_size\""); // may be nested; best-effort
    ar.image_h = ar.image_w;

    // Locate every occurrence of a 4-point cubic control set
    // Pattern: [[x,y],[x,y],[x,y],[x,y]]
    size_t pos = 0;
    Contour current;
    while ((pos = text.find("[[", pos)) != std::string::npos) {
        // Try to parse four consecutive [x,y] pairs
        BezierSegment seg{};
        size_t cursor = pos + 1;
        bool ok = true;
        for (int i = 0; i < 4; ++i) {
            auto open = text.find('[', cursor);
            auto close = text.find(']', open);
            if (open == std::string::npos || close == std::string::npos) {
                ok = false;
                break;
            }
            std::string pair = text.substr(open + 1, close - open - 1);
            // strip spaces
            pair.erase(std::remove_if(pair.begin(), pair.end(),
                                      [](char c) { return c == ' ' || c == '\n' || c == '\t'; }),
                       pair.end());
            auto comma = pair.find(',');
            if (comma == std::string::npos) {
                ok = false;
                break;
            }
            try {
                seg[i].x = std::stod(pair.substr(0, comma));
                seg[i].y = std::stod(pair.substr(comma + 1));
            } catch (...) {
                ok = false;
                break;
            }
            cursor = close + 1;
        }
        if (ok) {
            current.segments.push_back(seg);
            // Heuristic: if the next token looks like a new contour start, flush
            auto next = text.find_first_not_of(" \n\t,", cursor);
            if (next != std::string::npos && text[next] == ']') {
                if (!current.segments.empty()) {
                    ar.contours.push_back(std::move(current));
                    current = Contour{};
                }
            }
        }
        pos = cursor;
    }
    if (!current.segments.empty()) ar.contours.push_back(std::move(current));

    // Fallback: if no Beziers found, try to harvest simple polylines
    if (ar.contours.empty()) {
        // leave empty; caller will see zero score
    }
    return ar;
}

Vec3 de_casteljau(const BezierSegment& s, double t) {
    // Cubic de Casteljau, projected to XZ plane (Y = 0)
    auto lerp = [](Vec2 a, Vec2 b, double t) -> Vec2 {
        return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
    };
    Vec2 a = lerp(s[0], s[1], t);
    Vec2 b = lerp(s[1], s[2], t);
    Vec2 c = lerp(s[2], s[3], t);
    Vec2 d = lerp(a, b, t);
    Vec2 e = lerp(b, c, t);
    Vec2 p = lerp(d, e, t);
    return {p.x, 0.0, p.y};
}

} // namespace

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------
AnalyzerResult load_analyzer_json(std::string_view path) {
    return parse_analyzer_json(read_file(path));
}

std::vector<Vec3> tessellate_bezier(const BezierSegment& seg, int resolution, double y) {
    std::vector<Vec3> pts;
    pts.reserve(static_cast<size_t>(resolution) + 1);
    for (int i = 0; i <= resolution; ++i) {
        double t = static_cast<double>(i) / resolution;
        auto p = de_casteljau(seg, t);
        p.y = y;
        pts.push_back(p);
    }
    return pts;
}

TubeMesh build_tube_mesh(const std::vector<Vec3>& centerline, double radius, int radial_segments) {
    TubeMesh mesh;
    if (centerline.size() < 2) return mesh;

    const int N = static_cast<int>(centerline.size());
    const int R = radial_segments;

    // Build orthonormal frames (parallel transport)
    std::vector<Vec3> tangents(N), normals(N), binormals(N);
    for (int i = 0; i < N - 1; ++i) {
        Vec3 d{centerline[i + 1].x - centerline[i].x,
               centerline[i + 1].y - centerline[i].y,
               centerline[i + 1].z - centerline[i].z};
        double len = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
        if (len < 1e-9) len = 1.0;
        tangents[i] = {d.x / len, d.y / len, d.z / len};
    }
    tangents[N - 1] = tangents[N - 2];

    // Initial normal
    Vec3 t0 = tangents[0];
    Vec3 n0 = (std::abs(t0.y) < 0.9) ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
    // Gram-Schmidt
    double dot = n0.x * t0.x + n0.y * t0.y + n0.z * t0.z;
    n0 = {n0.x - dot * t0.x, n0.y - dot * t0.y, n0.z - dot * t0.z};
    double nlen = std::sqrt(n0.x * n0.x + n0.y * n0.y + n0.z * n0.z);
    normals[0] = {n0.x / nlen, n0.y / nlen, n0.z / nlen};
    binormals[0] = {t0.y * normals[0].z - t0.z * normals[0].y,
                    t0.z * normals[0].x - t0.x * normals[0].z,
                    t0.x * normals[0].y - t0.y * normals[0].x};

    for (int i = 1; i < N; ++i) {
        // Parallel transport
        Vec3 axis = {tangents[i - 1].y * tangents[i].z - tangents[i - 1].z * tangents[i].y,
                     tangents[i - 1].z * tangents[i].x - tangents[i - 1].x * tangents[i].z,
                     tangents[i - 1].x * tangents[i].y - tangents[i - 1].y * tangents[i].x};
        double axis_len = std::sqrt(axis.x * axis.x + axis.y * axis.y + axis.z * axis.z);
        if (axis_len < 1e-8) {
            normals[i] = normals[i - 1];
            binormals[i] = binormals[i - 1];
        } else {
            // Rotate previous normal around axis
            normals[i] = normals[i - 1]; // simplified; full Rodrigues omitted for brevity
            // Re-orthonormalize
            double d = normals[i].x * tangents[i].x + normals[i].y * tangents[i].y +
                       normals[i].z * tangents[i].z;
            normals[i] = {normals[i].x - d * tangents[i].x, normals[i].y - d * tangents[i].y,
                          normals[i].z - d * tangents[i].z};
            double nl = std::sqrt(normals[i].x * normals[i].x + normals[i].y * normals[i].y +
                                  normals[i].z * normals[i].z);
            if (nl > 1e-9) {
                normals[i] = {normals[i].x / nl, normals[i].y / nl, normals[i].z / nl};
            }
            binormals[i] = {tangents[i].y * normals[i].z - tangents[i].z * normals[i].y,
                            tangents[i].z * normals[i].x - tangents[i].x * normals[i].z,
                            tangents[i].x * normals[i].y - tangents[i].y * normals[i].x};
        }
    }

    // Generate vertices
    for (int i = 0; i < N; ++i) {
        for (int r = 0; r < R; ++r) {
            double angle = 2.0 * 3.141592653589793 * r / R;
            double ca = std::cos(angle), sa = std::sin(angle);
            Vec3 offset{radius * (ca * normals[i].x + sa * binormals[i].x),
                        radius * (ca * normals[i].y + sa * binormals[i].y),
                        radius * (ca * normals[i].z + sa * binormals[i].z)};
            mesh.positions.push_back({centerline[i].x + offset.x, centerline[i].y + offset.y,
                                      centerline[i].z + offset.z});
            double olen = std::sqrt(offset.x * offset.x + offset.y * offset.y + offset.z * offset.z);
            if (olen > 1e-9)
                mesh.normals.push_back({offset.x / olen, offset.y / olen, offset.z / olen});
            else
                mesh.normals.push_back({0, 1, 0});
        }
    }

    // Indices
    for (int i = 0; i < N - 1; ++i) {
        for (int r = 0; r < R; ++r) {
            int r2 = (r + 1) % R;
            std::uint32_t a = static_cast<std::uint32_t>(i * R + r);
            std::uint32_t b = static_cast<std::uint32_t>(i * R + r2);
            std::uint32_t c = static_cast<std::uint32_t>((i + 1) * R + r);
            std::uint32_t d = static_cast<std::uint32_t>((i + 1) * R + r2);
            mesh.indices.push_back(a);
            mesh.indices.push_back(c);
            mesh.indices.push_back(b);
            mesh.indices.push_back(b);
            mesh.indices.push_back(c);
            mesh.indices.push_back(d);
        }
    }
    return mesh;
}

std::vector<TubeMesh> build_meshes_from_analyzer(const AnalyzerResult& ar,
                                                 const SearchParams& params) {
    std::vector<TubeMesh> out;
    for (const auto& contour : ar.contours) {
        std::vector<Vec3> centerline;
        for (const auto& seg : contour.segments) {
            auto pts = tessellate_bezier(seg, params.curve_resolution_u);
            if (!centerline.empty() && !pts.empty()) {
                // skip duplicate first point
                centerline.insert(centerline.end(), pts.begin() + 1, pts.end());
            } else {
                centerline.insert(centerline.end(), pts.begin(), pts.end());
            }
        }
        if (centerline.size() >= 2) {
            out.push_back(build_tube_mesh(centerline, params.bevel_depth));
        }
    }
    return out;
}

void write_obj(std::string_view path, const std::vector<TubeMesh>& meshes) {
    std::ofstream out{std::string(path)};
    if (!out) throw std::runtime_error("Cannot write " + std::string(path));

    std::uint32_t vbase = 1;
    for (size_t mi = 0; mi < meshes.size(); ++mi) {
        const auto& m = meshes[mi];
        out << "o contour_" << mi << "\n";
        for (const auto& p : m.positions)
            out << "v " << p.x << " " << p.y << " " << p.z << "\n";
        for (const auto& n : m.normals)
            out << "vn " << n.x << " " << n.y << " " << n.z << "\n";
        for (size_t i = 0; i + 2 < m.indices.size(); i += 3) {
            auto a = m.indices[i] + vbase;
            auto b = m.indices[i + 1] + vbase;
            auto c = m.indices[i + 2] + vbase;
            out << "f " << a << "//" << a << " " << b << "//" << b << " " << c << "//" << c << "\n";
        }
        vbase += static_cast<std::uint32_t>(m.positions.size());
    }
}

void write_godot_tscn(std::string_view path, std::string_view mesh_resource_path,
                      const SearchParams& params) {
    std::ofstream out{std::string(path)};
    if (!out) throw std::runtime_error("Cannot write " + std::string(path));

    out << "[gd_scene load_steps=3 format=3]\n\n";
    out << "[ext_resource type=\"ArrayMesh\" path=\"" << mesh_resource_path
        << "\" id=\"1_mesh\"]\n\n";
    out << "[sub_resource type=\"StandardMaterial3D\" id=\"mat_wire\"]\n";
    out << "albedo_color = Color(0.2, 0.85, 1.0, 1)\n";
    out << "roughness = 0.4\n";
    out << "metallic = 0.1\n\n";
    out << "[node name=\"FidelityWireframeCharacter\" type=\"Node3D\"]\n\n";
    out << "[node name=\"MeshInstance3D\" type=\"MeshInstance3D\" parent=\".\"]\n";
    out << "mesh = ExtResource(\"1_mesh\")\n";
    out << "surface_material_override/0 = SubResource(\"mat_wire\")\n";
    out << "; generated with curve_resolution_u=" << params.curve_resolution_u
        << " bevel_depth=" << params.bevel_depth << "\n";
}

double score_meshes(const std::vector<TubeMesh>& meshes, const AnalyzerResult& ar) {
    size_t verts = 0;
    for (const auto& m : meshes) verts += m.positions.size();
    size_t contours = ar.contours.size();
    return static_cast<double>(verts) / 1000.0 + static_cast<double>(contours) / 10.0;
}

std::vector<RankedResult> run_parameter_search(std::string_view analyzer_json_path,
                                               std::string_view output_dir, int top_k) {
    AnalyzerResult ar = load_analyzer_json(analyzer_json_path);
    fs::create_directories(output_dir);

    // Discrete search space (same as Python pipeline)
    const std::vector<int> canny_t1s = {20, 30, 45};
    const std::vector<int> canny_t2s = {60, 90, 120};
    const std::vector<double> rdps = {0.5, 1.0, 2.0};
    const std::vector<int> gaussians = {3, 5, 7};
    const std::vector<int> res_us = {16, 32, 64};
    const std::vector<double> bevels = {0.0005, 0.001, 0.002};

    std::vector<RankedResult> ranked;
    int idx = 0;

    // Note: Canny / RDP / Gaussian already baked into the supplied JSON.
    // We only sweep the mesh-generation parameters that affect Godot output.
    for (int res : res_us) {
        for (double bev : bevels) {
            SearchParams p;
            p.curve_resolution_u = res;
            p.bevel_depth = bev;

            auto meshes = build_meshes_from_analyzer(ar, p);
            double s = score_meshes(meshes, ar);

            std::string tag = "c" + std::to_string(idx++);
            std::string obj_path = std::string(output_dir) + "/" + tag + ".obj";
            std::string tscn_path = std::string(output_dir) + "/" + tag + ".tscn";

            write_obj(obj_path, meshes);
            write_godot_tscn(tscn_path, "res://" + tag + ".obj", p);

            ranked.push_back({s, p, obj_path});
            std::cout << "  [" << tag << "] score=" << s << "  res=" << res
                      << "  bevel=" << bev << "  verts≈"
                      << (meshes.empty() ? 0 : meshes[0].positions.size()) << "\n";
        }
    }

    std::sort(ranked.begin(), ranked.end(),
              [](const RankedResult& a, const RankedResult& b) { return a.score > b.score; });
    if (static_cast<int>(ranked.size()) > top_k) ranked.resize(top_k);
    return ranked;
}

} // namespace fidelity
