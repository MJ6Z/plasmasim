# plasmasim
Software for computational plasma modelling and visualization in and around the grid of an inertial electrostatic containment device.

### Current:
* `MeshVisual.h` Reads glTF embedded files into mathplot and displays can also plot normals to the mesh. See [screenshots]{https://github.com/MJ6Z/plasmasim/tree/main/screenshots}
* command line arguments used to add normals to the visualization.

### Development plan:
* Use normals to construct E field around mesh.
* Use E field to calculate (and visualize) plasma behaviour around grid meshes.

## Dependencies

Clone this repo with submodules. These include tinygltf and mathplot, which itself has a submodule.
Currently, tinygltf won't compile with gcc-14.
```bash
git clone git@github.com:MJ6Z/plasmasim
cd plasmasim
git submodule update --init --recursive
```
## Usage
A filepath must be supplied. `examplemesh.gltf` is included in this repo.
`--normals` optionally plots normals to the mesh.

```bash
cmake -B build/
cd build && make && cd ..

./build/mesh_visual -f path/to/meshfile.gltf
```
