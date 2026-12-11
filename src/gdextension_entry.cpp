// gdextension_entry.cpp — thin GDExtension binder (optional)
// Compile only when BUILD_GDEXTENSION=ON and godot-cpp is available.
// Exposes a FidelityWireframe node that can load analyzer JSON and build meshes at runtime.

#if defined(GODOT_MODULE) || defined(GDEXTENSION)

#include "fidelity_wireframe.hpp"
#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>

using namespace godot;

class FidelityWireframe : public Node3D {
    GDCLASS(FidelityWireframe, Node3D)

    String json_path;
    int curve_resolution_u = 32;
    double bevel_depth = 0.001;

protected:
    static void _bind_methods() {
        ClassDB::bind_method(D_METHOD("set_json_path", "path"), &FidelityWireframe::set_json_path);
        ClassDB::bind_method(D_METHOD("get_json_path"), &FidelityWireframe::get_json_path);
        ClassDB::bind_method(D_METHOD("set_curve_resolution_u", "v"), &FidelityWireframe::set_curve_resolution_u);
        ClassDB::bind_method(D_METHOD("get_curve_resolution_u"), &FidelityWireframe::get_curve_resolution_u);
        ClassDB::bind_method(D_METHOD("set_bevel_depth", "v"), &FidelityWireframe::set_bevel_depth);
        ClassDB::bind_method(D_METHOD("get_bevel_depth"), &FidelityWireframe::get_bevel_depth);
        ClassDB::bind_method(D_METHOD("rebuild"), &FidelityWireframe::rebuild);

        ADD_PROPERTY(PropertyInfo(Variant::STRING, "json_path"), "set_json_path", "get_json_path");
        ADD_PROPERTY(PropertyInfo(Variant::INT, "curve_resolution_u"), "set_curve_resolution_u", "get_curve_resolution_u");
        ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "bevel_depth"), "set_bevel_depth", "get_bevel_depth");
    }

public:
    void set_json_path(const String& p) { json_path = p; }
    String get_json_path() const { return json_path; }
    void set_curve_resolution_u(int v) { curve_resolution_u = v; }
    int get_curve_resolution_u() const { return curve_resolution_u; }
    void set_bevel_depth(double v) { bevel_depth = v; }
    double get_bevel_depth() const { return bevel_depth; }

    void rebuild() {
        if (json_path.is_empty()) return;
        try {
            auto ar = fidelity::load_analyzer_json(json_path.utf8().get_data());
            fidelity::SearchParams params;
            params.curve_resolution_u = curve_resolution_u;
            params.bevel_depth = bevel_depth;
            auto tubes = fidelity::build_meshes_from_analyzer(ar, params);

            // Clear previous children
            while (get_child_count() > 0) {
                auto* c = get_child(0);
                remove_child(c);
                c->queue_free();
            }

            for (const auto& tube : tubes) {
                PackedVector3Array verts, norms;
                PackedInt32Array idx;
                for (const auto& p : tube.positions)
                    verts.push_back(Vector3(p.x, p.y, p.z));
                for (const auto& n : tube.normals)
                    norms.push_back(Vector3(n.x, n.y, n.z));
                for (auto i : tube.indices) idx.push_back(static_cast<int32_t>(i));

                Array arrays;
                arrays.resize(Mesh::ARRAY_MAX);
                arrays[Mesh::ARRAY_VERTEX] = verts;
                arrays[Mesh::ARRAY_NORMAL] = norms;
                arrays[Mesh::ARRAY_INDEX] = idx;

                Ref<ArrayMesh> mesh;
                mesh.instantiate();
                mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);

                auto* mi = memnew(MeshInstance3D);
                mi->set_mesh(mesh);
                add_child(mi);
            }
        } catch (...) {
            // swallow; editor-friendly
        }
    }
};

void initialize_fidelity_module(ModuleInitializationLevel p_level) {
    if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) return;
    ClassDB::register_class<FidelityWireframe>();
}

void uninitialize_fidelity_module(ModuleInitializationLevel p_level) {
    (void)p_level;
}

extern "C" {
GDExtensionBool GDE_EXPORT fidelity_wireframe_library_init(
    GDExtensionInterfaceGetProcAddress p_get_proc_address,
    const GDExtensionClassLibraryPtr p_library,
    GDExtensionInitialization* r_initialization) {
    godot::GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library, r_initialization);
    init_obj.register_initializer(initialize_fidelity_module);
    init_obj.register_terminator(uninitialize_fidelity_module);
    init_obj.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
    return init_obj.init();
}
}

#endif // GODOT_MODULE || GDEXTENSION
