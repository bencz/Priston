# cgltf

Unmodified `cgltf.h` from [cgltf v1.15](https://github.com/jkuhlmann/cgltf/tree/v1.15).
The MIT license is included at the end of the header. JSON tokenization uses its bundled jsmn parser.
`src/GltfBackend.cpp` is the only implementation translation unit; no network fetch is needed during builds.
The smLib3d adapter supplies allocation budgets and accepts self-contained GLB files; it does not invoke cgltf file I/O.
