// -*- C++ -*-
#include <iostream>
#include <cstdint>
#include <vector>
#include <unordered_map>
#include <stdexcept>
#include <string>
#include <sstream>
#include <array>
#include <sm/vvec>
#include <sm/vec>
#include <sm/mat>
#include <mplot/VisualModel.h>


#define TINYGLTF_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#if defined( WIN32 )
#pragma warning( push )
#pragma warning( disable : 4267 )
#endif
#include <tinygltf/tiny_gltf.h>
#if defined( WIN32 )
#pragma warning( pop )
#endif

namespace mplot
{


    //Read .GLtf embedded files.
    struct reader
    {
        std::string filename;
        std::string base_dir = "";
        mplot::meshgroup mesh;
        bool read_success = false;

        reader (const std::string& _filename)
        {
            this->filename = _filename;
            this->read();
        }

        void read()
        {
            tinygltf::Model model;    // This struct matches the layout of mplot::meshgroup
            tinygltf::TinyGLTF loader;
            std::string err = "";
            std::string warn = "";

            bool r_loader = loader.LoadASCIIFromFile (&model, &err, &warn, this->filename);
            if (!warn.empty()) { std::cerr << "glTF WARNING: " << warn << std::endl; }
            if (r_loader == false) {
                std::cerr << "Failed to load GLTF file '" << filename << std::endl;
                return;
            }

            // Calculate and store the path to the file bar the file iteself for relative includes
            this->base_dir = "";
            std::size_t slashPos = filename.find_last_of ("/\\") + 1; // (+1 to include the slash)
            if (slashPos != std::string::npos) { this->base_dir = filename.substr (0, slashPos); }


            // Process nodes (to get the mesh)
            sm::mat<float, 4> root_transform;
            std::vector<int32_t> root_nodes (model.nodes.size(), 1);
            for (auto& gltf_node : model.nodes) {
                for (int32_t child : gltf_node.children) { root_nodes[child] = 0; }
            }

            for (size_t i = 0; i < root_nodes.size(); ++i) {
                if (!root_nodes[i]) { continue; }
                auto& gltf_node = model.nodes[i];
                this->process_node (model, gltf_node, root_transform);
            }

            this->read_success = true;
        }

        /**
         * Copy data from the buffer identified by accessor_idx into the output vvec.
         *
         * \tparam T The type of the data elements in output. May be a scalar such as float or double, or a
         * fixed size data type such as sm::vec<float, 3> or float3
         *
         * \param model The initialized (by a tinygltf::TinyGLTF loader) tinygltf model reference.
         *
         * \param accessor_idx An integer index for the accessor to the glTF buffer
         *
         * \param output The output vvec. This will be resized, then filled with a *copy* of the data held
         * in the TinyGLTF model.
         */
        template<typename T>
        void get_buffer (const tinygltf::Model& model, const int32_t accessor_idx, std::vector<T>& output)
        {
            constexpr bool debug_get_buffer = false;

            if (accessor_idx == -1) { return; }

            const tinygltf::Accessor& gltf_accessor      = model.accessors[accessor_idx];
            const tinygltf::BufferView& gltf_buffer_view = model.bufferViews[gltf_accessor.bufferView];
            const int32_t elmt_cmpt_byte_size = tinygltf::GetComponentSizeInBytes(gltf_accessor.componentType);
            const int32_t cmpts_in_type  = tinygltf::GetNumComponentsInType(gltf_accessor.type);

            if (elmt_cmpt_byte_size == (static_cast<int32_t>(sizeof(T)) / cmpts_in_type)) {
                output.resize (gltf_accessor.count);
                // copy data from model.buffers[gltf_buffer_view.buffer].data (vector<unsigned char>) to vvec_of_vec.
                if constexpr (debug_get_buffer) {
                    std::cerr << "Memcpy " << gltf_accessor.count * elmt_cmpt_byte_size * cmpts_in_type
                              << " bytes from accessor index " << accessor_idx << ", buffer view byte offset is " << gltf_buffer_view.byteOffset << "\n";
                }
                std::memcpy (output.data(),
                             model.buffers[gltf_buffer_view.buffer].data.data() + gltf_buffer_view.byteOffset,
                             gltf_accessor.count * elmt_cmpt_byte_size * cmpts_in_type);
            } else if (elmt_cmpt_byte_size < (static_cast<int32_t>(sizeof(T)) / cmpts_in_type)) {
                std::stringstream ee;
                ee << "Failed to memcpy in get_buffer because elmt_cmpt_byte_size " << elmt_cmpt_byte_size
                   << " < sizeof(T) = " << static_cast<int32_t>(sizeof(T))
                   << "\n sizeof(T)/cmpts_in_type = " << (static_cast<int32_t>(sizeof(T)) / cmpts_in_type);
                throw std::runtime_error (ee.str());
            } else {
                std::stringstream ee;
                ee << "Failed to memcpy in get_buffer!\n cmpts_in_type = " << cmpts_in_type
                   << "\n elmt_cmpt_byte_size = " <<  elmt_cmpt_byte_size
                   << "\n sizeof(T) = " << static_cast<int32_t>(sizeof(T))
                   << "\n sizeof(T)/cmpts_in_type = " << (static_cast<int32_t>(sizeof(T)) / cmpts_in_type);
                throw std::runtime_error (ee.str());
            }
        }

        // Process nodes to read mesh
        void process_node (const tinygltf::Model& model, const tinygltf::Node& gltf_node, const sm::mat<float, 4>& parent_matrix)
        {
            constexpr bool debug_gltf = true;

            std::cerr << "Process node " << gltf_node.name << std::endl;

            sm::mat<float, 4> translation;
            if (!gltf_node.translation.empty()) {
                auto tr = sm::vec<double>{ gltf_node.translation[0], gltf_node.translation[1], gltf_node.translation[2] };
                sm::vec<float> trf = tr.as<float>();
                translation.translate (trf);
            }
            sm::mat<float, 4> rotation;
            if (!gltf_node.rotation.empty()) {
                sm::quaternion<double> q(gltf_node.rotation[3], gltf_node.rotation[0], gltf_node.rotation[1], gltf_node.rotation[2]);
                rotation.rotate (q);
            }
            sm::mat<float, 4> scale;
            if (!gltf_node.scale.empty()) {
                scale.scale (sm::vec<double>({ gltf_node.scale[0], gltf_node.scale[1], gltf_node.scale[2] }).as<float>());
            }
            sm::mat<float, 4> matrix;
            if (!gltf_node.matrix.empty()) {
                for (uint32_t i = 0; i < 16; ++i) { matrix.arr[i] = static_cast<float>(gltf_node.matrix[i]); }
            }
            const sm::mat<float, 4> node_xform = parent_matrix * matrix * translation * rotation * scale;

            if (gltf_node.mesh != -1) {
                const auto& gltf_mesh = model.meshes[gltf_node.mesh];
                if constexpr (debug_gltf == true) {
                    std::cerr << "Processing glTF mesh: '" << gltf_mesh.name << "'\n";
                    std::cerr << "\tNum mesh primitive groups: " << gltf_mesh.primitives.size() << std::endl;
                }
                if (true) {
                    std::cerr << "Have head node; read mesh(es)\n";
                    for (auto& gltf_primitive : gltf_mesh.primitives) {
                        if (gltf_primitive.mode != TINYGLTF_MODE_TRIANGLES) { throw std::runtime_error ("Non-triangle primitive"); }
                        std::cerr << "Have head mesh; reading it\n";
                        mesh.name = gltf_mesh.name;
                        // Indices
                        {
                            const tinygltf::Accessor& _accessor = model.accessors[gltf_primitive.indices];
                            const int32_t elmt_cmpt_byte_size = tinygltf::GetComponentSizeInBytes (_accessor.componentType);
                            const int32_t cmpts_in_type  = tinygltf::GetNumComponentsInType (_accessor.type);
                            if (cmpts_in_type != 1) { throw std::runtime_error ("Expect 1 component in type for indices"); }
                            if (elmt_cmpt_byte_size == 4) {
                                this->get_buffer<uint32_t> (model, gltf_primitive.indices, mesh.indices);
                            } else if (elmt_cmpt_byte_size == 2) {
                                std::vector<uint16_t> hmi16;
                                this->get_buffer<uint16_t> (model, gltf_primitive.indices, hmi16);
                                // copy to mesh.indices
                                mesh.indices.resize (hmi16.size());
                                for (uint32_t i = 0; i < hmi16.size(); ++i) { mesh.indices[i] = hmi16[i]; }
                            } else {
                                throw std::runtime_error ("Deal with 1 byte or 8 byte index size");
                            }
                        }
                        mesh.transform = node_xform;
                        if constexpr (debug_gltf == true) { std::cerr << "\t\tNum triangles is indices size/3: " << mesh.indices.size() / 3 << std::endl; }
                        // Positions
                        assert (gltf_primitive.attributes.find( "POSITION" ) !=  gltf_primitive.attributes.end());
                        const int32_t pos_accessor_idx = gltf_primitive.attributes.at ("POSITION");
                        this->get_buffer<sm::vec<float>> (model, pos_accessor_idx, mesh.positions);
                        if constexpr (debug_gltf == true) { std::cerr << "\t\tNum vertices(positions count): " << mesh.positions.size() << std::endl; }

                        const auto& pos_gltf_accessor = model.accessors[pos_accessor_idx];
                        sm::vec<double> minvals = { pos_gltf_accessor.minValues[0], pos_gltf_accessor.minValues[1], pos_gltf_accessor.minValues[2] };
                        sm::vec<double> maxvals = { pos_gltf_accessor.maxValues[0], pos_gltf_accessor.maxValues[1], pos_gltf_accessor.maxValues[2] };
                        mesh.object_aabb = sm::range<sm::vec<float>> (minvals.as<float>(), maxvals.as<float>());
                        mesh.world_aabb = sm::range<sm::vec<float>> ((node_xform * mesh.object_aabb.min).less_one_dim(),
                                                                          (node_xform * mesh.object_aabb.max).less_one_dim());
                        // Normals
                        auto normal_accessor_iter = gltf_primitive.attributes.find ("NORMAL");
                        if (normal_accessor_iter != gltf_primitive.attributes.end()) {
                            if constexpr (debug_gltf == true) { std::cerr << "\t\tHas vertex normals: true\n"; }
                            const int32_t normal_accessor_idx = gltf_primitive.attributes.at ("NORMAL");
                            this->get_buffer<sm::vec<float>> (model, normal_accessor_idx, mesh.normals);
                        }
                        // omit to read texture coordinates
                        // omit handling of vertex colours
                    }
                }

            } else if (!gltf_node.children.empty()) {
                for (int32_t child : gltf_node.children) {
                    this->process_node (model, model.nodes[child], node_xform);
                }
            }
        }

    };

    //This class can read and create a mesh visual.
    template<int glver = mplot::gl::version_4_1>
    class MeshVisual : public VisualModel<glver>
    {
    public:
        MeshVisual() {}

        //! Initialise with offset.int i;
        MeshVisual(const sm::vec<float, 3> _offset, [[maybe_unused]] const mplot::meshgroup* mesh = nullptr)
        {
            this->viewmatrix.translate(_offset);
            this->mesh = mesh;
        }

        //! Initialize vertex buffer objects and vertex array object.
        void initializeVertices()
        {
            this->computeMeshgroup (*this->mesh);
        }
        const mplot::meshgroup* mesh = nullptr;

    };

} // namespace mplot
