Telltale D3DMesh Studio
Viewer and editor for The Walking Dead: The Telltale Definitive Series.
Opens .d3dmesh (version 55), .skl, .prop, .d3dtx (version 9), .anm, .chore, .ptable and .scene. Windows 10 or 11, 64-bit, OpenGL 3.3 or newer.

START
  1. Run TelltaleD3DMeshStudio.exe and drop your extracted files on it.
  2. File > Add asset folder: choose the folder with your extracted .d3dtx and .prop files (subfolders included).
  A .skl whose name matches the start of the mesh name, in the same folder, loads automatically.

EXPORT AND IMPORT (FBX, DAE, glTF, GLB; export only: PMX)
  Scale sets the size of an exported model; 1 is the original size.
  PMX is for MikuMikuDance. It comes with a MikuMikuEffect shader: an .emd beside the model and a
  folder with one .fx per material and the shared .fxsub files. Keep them together and keep the .emd named like the .pmx.
  File > Export model (Ctrl+E): selected mesh or all visible meshes, with up to four UV layers, materials, normals,
  vertex colours, PNG textures, and the skeleton with bone weights when a .skl is open.
  File > Import model into mesh (Ctrl+I): the file replaces the shape of the selected .d3dmesh. The mesh keeps its game
  materials; keep the exported object and material names and everything is matched for you. Up to 65,535 vertices.
  The .skl is not changed by an import. In glTF and GLB, vertex colours are a custom attribute (_TTCOLOR0); in Blender,
  tick Data > Mesh > Attributes when exporting to keep edits to them. If they are missing, the originals are reused.

ANIMATION (.anm, .chore, .ptable)
  Open the model and its .skl first, then the animation file. It plays in the Animation window at the bottom.
  .anm: pose bones with Pose preview in the Skeleton window, then Set key. Drag keys in the "All bones" row to move them.
  .chore: click a bar or agent to edit it in Properties, drag a bar to move it. Plays the .anm files it can find.
  .ptable: links speech sounds to mouth poses. The poses are separate .anm files; add their folder to see them.
  Export model can include the open animation. Animations cannot be imported from other formats.

SCENES (.scene)
  A scene lists agents (characters, objects, cameras, lights...) and where they start. The models are separate files: add
  the folder with your extracted .prop, .d3dmesh and .d3dtx files, and they appear in place.
  Properties shows the agent list. Click an agent there or in the view to edit its name, position, rotation, attachment
  and all its properties. Double-click to go to it. Cameras have Look through, and Set from view.
  Markers above the view chooses what is marked. Export model can export everything in view, placed as in the scene.
  The scene's own lights and fog are not used in the view, and characters stand in their default pose.

TEXTURES
  The Textures tab lists the textures a mesh uses. Export as PNG, TGA or DDS; Replace puts an image into the .d3dtx.
  Without a mesh: drop .d3dtx files on the window, or use File > Export .d3dtx textures / Replace a .d3dtx texture.
  Replaced textures are marked * until you save: Save writes the .d3dtx (original kept as .bak), Save as writes a new one,
  Revert goes back to the file on disk. You can also drop an image named like a game texture on the window.

GRAPHIC BLACK
  Press K or click Graphic Black above the model. Settings are in the Lighting window. Preview only.
  If nothing changes, click Reset in the Shader editor: a surface shader saved by an earlier version is in use.

NOTES
  The first save of a file keeps the original beside it as .bak.
  Shaders you edit are GLSL previews, stored in %APPDATA%\D3DMeshStudio\shaders. They are not written into game files.
  To add readable names for hashes, put a .HashDB file or a names.txt (one name per line) next to the exe.

BUILDING
  Linux: install g++-mingw-w64-x86-64-posix, then run build.sh.
  src/test.cpp is the format test: g++ -std=c++17 -w src/test.cpp src/core.cpp src/names.cpp src/anim.cpp src/scenefile.cpp src/tex_write.cpp third/bc7enc.c -lpthread -o test && ./test *.d3dmesh *.skl *.anm
  src/test_model.cpp exports and re-imports meshes in all four formats (see its first line).

CREDITS
  File format knowledge and the name list: d3dmesh-to-gltf, Copyright 2014 Random Talking Bush, 2021 sassy-or-clement (MIT; see licenses).
  Structure and key names: TelltaleToolLib by Lucas Saragosa, and Telltale-Editor by the Telltale Modding Group (Apache 2.0; see licenses).
  Compressed animation keys: TelltaleHydra by Asil Zogby (MIT; see licenses), with corrections from the Telltale-D3DMesh-Addon format notes.
  Dear ImGui, ufbx, cgltf, pugixml, bc7enc (MIT), stb_image and stb_image_write (public domain / MIT).
  Not affiliated with Telltale Games or Skybound.
