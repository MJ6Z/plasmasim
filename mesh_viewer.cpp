#include <iostream>
#include <string>
#define ARGS_NOEXCEPT 1
#include <args/args.hxx> // github.com/Taywee/args


#include <mplot/Visual.h>
#include <mplot/NormalsVisual.h>
#include <mplot/ColourMap.h>
#include <mplot/SphereVisual.h>
#include <mplot/ColourBarVisual.h>
#include <mplot/compoundray/EyeVisual.h>
#include <MeshVisual.h>

int main (int argc, char** argv)
{
    args::ArgumentParser ap ("MeshVisualizer", "Have a nice day.");

    args::ValueFlag<std::string> a_fname  (ap, "filepath", "path/to/meshfile.gltf",       {'f'});
    args::Flag normals (ap, "normals", "Show mplot::NormalsVisual for the mesh.", {"n", "normals"});

    ap.ParseCLI (argc, argv);

    std::string filename = "";

    if (a_fname) {
        filename = args::get (a_fname);
    } else {
        std::cerr << ap;
        return -1;
    }

    // Read
    mplot::reader mplot_reader (filename);
    if (mplot_reader.read_success == false) { return -1; }

    // Now view
    auto v = mplot::Visual<>(1024, 768, "MeshVisual for plasmasim");
    v.lightingEffects (true);

    mplot::meshgroup* mesh_ptr = nullptr;
    mesh_ptr = reinterpret_cast<mplot::meshgroup*>(&mplot_reader.mesh);



    mplot_reader.mesh.single_colour = {0.345f, 0.122f, 0.082f};
    auto eyevm = std::make_unique<mplot::MeshVisual<>> (sm::vec<>{}, mesh_ptr);
    v.bindmodel (eyevm);
    eyevm->finalize();

    [[maybe_unused]]mplot::MeshVisual<>* ep = v.addVisualModel (eyevm);

    //ep->scaleViewMatrix (1000.0f);

    // Create an associate normals model
if(args::get(normals)){
    auto nrm = std::make_unique<mplot::NormalsVisual<>> (ep);
    v.bindmodel (nrm);
    nrm->finalize();
    v.addVisualModel (nrm);
    };

    v.keepOpen();

    return 0;
}
