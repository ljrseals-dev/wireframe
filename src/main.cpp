// main.cpp — CLI entry for the Godot C++23 fidelity wireframe pipeline
#include "fidelity_wireframe.hpp"

#include <iostream>
#include <string>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: fidelity_wireframe <analyzer.json> [output_dir]\n"
                  << "  analyzer.json  – JSON emitted by RobLe3/cc-blender-skill wireframe_analyzer.py\n"
                  << "  output_dir     – directory for .obj + .tscn (default: ./out)\n";
        return 1;
    }

    std::string json_path = argv[1];
    std::string out_dir = argc > 2 ? argv[2] : "./out";

    std::cout << "[fidelity-wireframe] C++23 Godot pipeline\n"
              << "  input : " << json_path << "\n"
              << "  output: " << out_dir << "\n";

    try {
        auto ranked = fidelity::run_parameter_search(json_path, out_dir, 5);
        std::cout << "\n[Top " << ranked.size() << "]\n";
        for (const auto& r : ranked) {
            std::cout << "  score=" << r.score
                      << "  res_u=" << r.params.curve_resolution_u
                      << "  bevel=" << r.params.bevel_depth
                      << "  → " << r.mesh_path << "\n";
        }
        std::cout << "\nImport the .obj files (or generated .tscn) into a Godot 4.x project.\n"
                  << "Recommended: drop into res:// and let Godot reimport as ArrayMesh.\n";
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
