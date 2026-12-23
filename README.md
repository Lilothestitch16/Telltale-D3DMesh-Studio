# Telltale D3DMesh Studio

A Windows viewer and editor for models, materials and animations from **The Walking Dead: The Telltale Definitive Series**.

Open the game's meshes, skeletons, property sets, textures and animations, edit them, and move models to and from Blender and other 3D programs.

![Kenny exported to Blender, and the import window](preview.png)

> [!NOTE]
> Edited files are checked by re-reading them before they are saved, but they have not been tested inside the game. Start with one small change, and keep your backups.

## Contents

- [Supported files](#supported-files)
- [Requirements](#requirements)
- [Getting started](#getting-started)
- [Features](#features)
- [Exporting and importing models](#exporting-and-importing-models)
- [Textures](#textures)
- [Animations, chores and phoneme tables](#animations-chores-and-phoneme-tables)
- [Scenes](#scenes)
- [Editing shaders](#editing-shaders)
- [Controls](#controls)
- [Known limits](#known-limits)
- [Troubleshooting](#troubleshooting)
- [Building from source](#building-from-source)
- [Credits](#credits)

## Supported files

| File | View | Edit and save | Notes |
| --- | --- | --- | --- |
| `.d3dmesh` | Yes | Yes | Version 55 |
| `.skl` | Yes | Yes | Joint position, rotation, movement scales and limits |
| `.prop` | Yes | Yes | Unrecognised property types are kept unchanged |
| `.d3dtx` | Yes | Replace | Version 9, 2D textures. See [Textures](#textures) |
| `.anm` | Yes | Yes | Bone keys. Other value types are listed and kept unchanged |
| `.chore` | Yes | Yes | Timeline, agents and resources |
| `.ptable` | Yes | Yes | Lip-sync tables |
| `.scene` | Yes | Yes | Agents, placement and all their properties |
| `.fbx` `.dae` `.gltf` `.glb` | Through import | Through export | See [below](#exporting-and-importing-models) |

`.ttarch2` archives are not supported. Extract their contents with another tool first.

## Requirements

- Windows 10 or 11, 64-bit
- A graphics driver with OpenGL 3.3 or newer
- Files extracted from your own copy of the game

There is no installer, and nothing else needs to be installed.

## Getting started

1. Unzip the download and run `TelltaleD3DMeshStudio.exe`.
2. Drop a `.d3dmesh` file on the window.
3. Choose **File > Add asset folder** and pick the folder that holds your extracted textures and `.prop` files. Subfolders are included.

If a `.skl` sits next to the mesh and its name matches the start of the mesh's name, it loads automatically.

When textures are missing, a **textures not found** button appears in the viewport. Click it to see or copy the list.

## Features

### Viewing

- Load several meshes together, such as a body and a head.
- Preview the inked look, with normal, specular and detail maps, transparent hair and an outline.
- Turn on **Graphic Black** for the heavy black shadows of the Definitive Series. See [below](#graphic-black).
- Switch to other views: diffuse, normals, tangents, UV sets 1 to 4, vertex colours and alpha, specular, gloss, bone weights and more.
- Click the arrow beside a mesh in **Scene** to list its objects. Show or hide each one, or Shift-click to show only that one. Hidden objects are still exported.
- Hide surfaces that face away from you with **Cull** (backface culling). With **Ink** on, the outline can show as black where a surface is hidden.
- Pose joints to test the bone weights. Poses are a preview until you record them in an animation.
- Adjust the lights, outline, detail lines and background.

### Graphic Black

Press `K` or click **Graphic Black** above the model. Areas that get little light turn solid black, and the main light casts shadows. The settings are in the **Lighting** window:

| Setting | Effect |
| --- | --- |
| Cast shadows | Lets parts of the model shade each other, such as a cap over a face |
| Threshold | Higher values turn more of the model black |
| Softness | How gradual the edge of the black is |
| Black strength | How dark the black areas get |
| Fade distance | Where the effect fades out, measured from the camera |

Move the light with **Direction** and **Height** to change where the black falls. This recreates the game's option for the preview only. It isn't written to game files or included in exports.

### Editing materials

- Change textures, colours, values and switches.
- Add parameters that the mesh normally inherits from its parent material. The list shows what each shader accepts.
- Copy materials between meshes, or import and export them as `.prop` files.
- Give a material the compiled shader of another material with **Paste > Shader only**.

### Saving

- Undo and redo work for every edit, including model imports.
- The first save of a file keeps the original beside it with a `.bak` extension.
- Data the editor doesn't understand is written back exactly as it was.

## Exporting and importing models

### Export

**File > Export model** (`Ctrl+E`) writes FBX, Collada (DAE), glTF, GLB or PMX (MikuMikuDance). Choose the selected mesh or all visible meshes.

| Included | Details |
| --- | --- |
| UV layers | All of them, up to four |
| Normals and materials | Always |
| Vertex colours | Optional |
| Textures | Diffuse and normal maps as PNG. GLB stores them inside the file; the others use a folder beside it |
| Skeleton and bone weights | Optional, and needs an open `.skl` |
| Animation | Optional. The open `.anm`, `.chore` or `.ptable`, at 30 frames per second. Not in PMX |
| Scale | Any size. 1 is the original size, in metres; for PMX, 1 is the usual MMD size |

### MikuMikuDance (PMX)

Choose **MikuMikuDance (.pmx)** as the format. With the shader option on, you get:

| File | Contents |
| --- | --- |
| `name.pmx` | The model, with bones and weights. Extra UV sets and vertex colours are stored as additional UVs |
| `name.emd` | Tells the MikuMikuEffect (MMEffect) add-on which `.fx` each material uses |
| `name_fx/material.fx` | One shader file per material, named after the material, with its textures and values |
| `name_fx/TelltaleSettings.fxsub` | Settings shared by all materials: light, Graphic Black and ink lines |
| `name_fx/TelltaleShader.fxsub` | The shader code that every `.fx` uses |
| `Tex` | The textures as PNG. Models exported to the same folder share it |

Keep these files together, and give the `.emd` the same name as the `.pmx`. MMEffect then loads it with the model. If it doesn't, open MMEffect's Effect Mapping window, select the model and load the `.emd` from the File menu.

The `.emd` lists materials by number. If you reorder or delete materials in a PMX editor, change the numbers to match.

- The shader starts with your current **Lighting** settings. To change them later, edit `TelltaleSettings.fxsub` in a text editor and reload the model. For example, `GRAPHIC_BLACK 1` turns on Graphic Black. To change one material, edit its own `.fx`.
- Turn on self shadow in MMD for cast shadows.
- **MMD bone names and leg IK** lets MMD motions find the bones. The model stands in a T-pose, while most motions expect lowered arms, so arms may sit too high until you correct them.
- There are no face sliders or physics. The face is posed with its bones.
- PMX files can't be imported back.

### Import

**File > Import model into mesh** (`Ctrl+I`) replaces the shape of the selected `.d3dmesh`. You can also drop a model file on the window.

1. Open the `.d3dmesh` you want to change, along with its `.skl`.
2. Import your model.
3. Check the objects, materials and scale in the import window, then click **Import**.
4. Save with `Ctrl+S`.

The mesh keeps its game materials. If the model has no bone weights, UVs or vertex colours, they are copied from the original mesh.

### Tips for Blender

- **Use FBX if you're unsure.** It keeps UV layer names and vertex colours without extra settings.
- **Keep the object and material names** from the export, so they are matched for you. Suffixes such as `.001` are fine.
- **Use smooth shading where you can.** Flat shading splits vertices, which uses up the vertex limit faster.
- **For glTF and GLB,** turn on **Data > Mesh > Attributes** when exporting if you changed the vertex colours.
- **Turn off mesh compression** for glTF and GLB. Compressed files are refused.

## Textures

The **Textures** tab next to the viewport lists the textures of the selected mesh, of every visible mesh, or every `.d3dtx` in your folders. You don't need a mesh: drop your `.d3dtx` files on the window and they are listed here. Click one to see it at full size. You can look at each colour channel, zoom, and draw the UVs of the objects that use it.

### Export

**Export** saves one texture or the whole list. You can also:

- Choose **File > Export .d3dtx textures** and pick any number of files.
- Right-click a texture in **Textures**, **Scene** or **Assets**.
- Use the arrow beside a texture in **Material**.

| Format | Use it for |
| --- | --- |
| PNG, TGA | Editing. Full size, with transparency |
| DDS | An exact copy of the game's data, with all mip levels. Normal maps keep the game's channel order, so their colours look different |

### Replace

1. Select a texture and click **Replace**, use **File > Replace a .d3dtx texture** or the same menus as above, or drop an image on the window. An image with the same name as a game texture is matched to it.
2. Check the size and format. The original's format is chosen for you.
3. Click **Apply** to see the result on the model. Nothing is written yet, and the texture is marked with `*`.
4. Save the `.d3dtx`:
   - **Save** (`Ctrl+S` in the Textures tab) overwrites the texture. The original is kept as `.bak` the first time.
   - **Save as** writes a separate `.d3dtx` and leaves the original alone.
   - **Revert** goes back to the file on disk.

**File > Save all** also saves changed textures, and the app warns you about unsaved ones when you exit.

- Use sizes such as 512, 1024 or 2048.
- BC1 has no transparency. Choose BC3 if your image needs it.
- A DDS in the same format and size is copied without recompressing.
- `Ctrl+Z` doesn't undo a replacement. Use **Revert** before saving, or restore the `.bak` file afterwards.
- Cube maps, 3D textures and BC6H can't be written.

## Animations, chores and phoneme tables

Open the model and its `.skl`, then open an `.anm`, `.chore` or `.ptable`. It appears in the **Animation** window at the bottom. If no open skeleton fits, the app looks for one in the same folder.

You can play, loop, scrub, and change the speed and strength. These controls only affect the preview.

### Animations (`.anm`)

1. Move the playhead to the time you want.
2. Select a bone and turn it with **Pose preview** in the **Skeleton** window.
3. Click **Set key**. Every bone you posed is recorded.

Drag a key in the **All bones** row to move all keys at that time. **Delete key** and **Length** remove keys and change the duration. A bone with a single key holds that pose for the whole animation.

Some animations hold one still pose, such as the game's face expressions. They have nothing to play, but the pose is applied.

### Chores (`.chore`)

A chore is a timeline that tells agents (characters, cameras, objects) which animations to use and when.

- Click a bar or an agent to edit it in **Properties**.
- Drag a bar to move it in time.
- Select an agent to add another animation at the playhead.

The preview plays the selected agent's animations if their `.anm` files are in an indexed folder. Other content, such as nested chores, look-at targets, sound and cameras, is not played.

### Phoneme tables (`.ptable`)

A phoneme table links each speech sound to a mouth pose. Change the pose, strength or speed, add or remove sounds, and click an arrow to see a pose on the model. The poses are separate `.anm` files, so add the folder that holds them.

## Scenes

A `.scene` file lists **agents** (characters, objects, cameras, lights, triggers) and where each one starts. It does not contain the models. Those are in separate `.prop`, `.d3dmesh` and `.d3dtx` files, so use **File > Add asset folder** first and they appear in place. Agents without a model are shown as markers, and a button above the view lists the files that were not found.

### Looking around

- Click an agent in the view or in the **Properties** list. Double-click it in the list to go to it.
- **Markers** chooses which kinds are marked. Lights and groups are off at first, because there can be hundreds. It can also show agents that start hidden.
- The checkbox beside an agent hides it in the view only. It does not change the file.
- Select a camera and click **Look through** to see its view. Drag in the view to leave.

### Editing

| Action | How |
| --- | --- |
| Move or turn | Drag **Position** or **Rotation** |
| Attach to another agent | **Attached to**. The agent stays where it is |
| Rename | **Name**. Attachments and light rigs in the same scene follow. Chores and scripts do not |
| Add, copy or delete | Buttons under the list. Agents attached to a deleted one stay in place |
| Move a camera to your view | **Set from view** |
| Change fog, Graphic Black and other scene settings | Select the agent with the same name as the scene, and use the property list |
| Edit a model's materials | **Edit** beside the mesh name. Changes show in the scene |
| Linked scenes | **Scene file** at the top |

**Export model** can export everything in view, placed as in the scene.

### What the view leaves out

- The scene's lights, fog and Graphic Black values. The **Lighting** window is used instead.
- Particles, sound, triggers and scripts.
- Poses: characters stand in their default pose.
- Attachments to a bone are placed at the parent's origin.

## Editing shaders

The **Shader editor** panel holds the GLSL code that draws the viewport. It updates as you type, and the last working version stays in use if there is an error.

These shaders recreate the game's look from its material values. They only affect the preview: the game's own shaders are precompiled and can't be edited here.

Material values are filled in by name:

```glsl
uniform vec3 m_diffuse_color = vec3(1.0);     // "Material - Diffuse Color"
uniform sampler2D t_diffuse_texture;          // "Material - Diffuse Texture"
uniform bool has_diffuse_texture;             // true when that texture is loaded
```

The value after `=` is used when neither the material nor its parent sets one. **Parameters** lists every declaration for the selected material and copies the one you click.

Saved shaders are stored in `%APPDATA%\D3DMeshStudio\shaders`.

## Controls

| Input | Action |
| --- | --- |
| Drag | Orbit |
| Right-drag, middle-drag or `Shift` + drag | Pan |
| Mouse wheel | Zoom |
| Click the model | Select a material, or a joint when bones are shown |
| Double-click a joint in the list | Zoom to it |
| `F` | Fit the model in view, or zoom to the selected bone while bones are shown |
| `W` / `B` / `G` / `K` / `C` | Wireframe / bones / grid / Graphic Black / backface culling |
| `Space` | Play or pause |
| `Ctrl+O` | Open |
| `Ctrl+S` / `Ctrl+Shift+S` | Save / Save as |
| `Ctrl+E` / `Ctrl+I` | Export / import a model |
| `Ctrl+Z` / `Ctrl+Y` | Undo / redo |
| `F5` | Compile the shader |

## Known limits

- Scene support was tested with 15 scenes. Their own models were not available, so placing models was checked with stand-ins. Edited scenes have not been tested in the game.
- An import needs an existing `.d3dmesh`. Game meshes can't be created from scratch.
- A mesh can have up to 65,535 vertices and 256 bones.
- Importing a model doesn't change the `.skl`.
- Animations can be exported but not imported from FBX, DAE, glTF or GLB.
- Animations in the older compressed format (`CompressedSkeletonPoseKeys`) can't be played. They are kept unchanged.
- If a mesh has several detail levels, an import replaces them with one.
- Meshes that store CPU skinning data can be viewed but not imported into.
- Game files store hashes instead of names. Most names are known; the rest appear as a hash, "Unnamed" or a description in brackets.
- Development and testing used one character, Kenny, so other files may show problems. Only one `.anm`, one `.chore` and one `.ptable` from the game were available for testing.

## Troubleshooting

| Problem | What to try |
| --- | --- |
| Graphic Black or a newer view does nothing | Your saved surface shader is older than this feature. Click **Reset** in the Shader editor |
| Detail lines are not pure black | Your saved surface shader is from an older version. Click **Reset** in the Shader editor |
| An inspection view is grey | The mesh does not have that UV set or colour layer |
| The model is grey | Add the folder with its textures: **File > Add asset folder** |
| Hair or eye layers are missing | Transparent parts stay hidden until their texture is found |
| The shading looks wrong after an update | Click **Reset** in the Shader editor; an older saved shader may be in use |
| The imported model is tiny or huge | Click **Detect** next to **Scale** in the import window |
| Textures look upside down after an import | Undo, then import again with **Flip UVs vertically** |
| The program says it needs OpenGL 3.3 | Update your graphics driver |
| You see hashes instead of names | Put a `.HashDB` file, or a `names.txt` with one name per line, next to the exe. You can also drop a `.HashDB` on the window |

## Building from source

The app is written in C++17 and built with MinGW-w64. All libraries are included in the source package.

On Ubuntu or Debian:

```sh
sudo apt install g++-mingw-w64-x86-64-posix
sh build.sh
```

This creates `TelltaleD3DMeshStudio.exe`.

### Tests

The format test saves files again and compares the bytes, tries edits, and feeds in damaged data. Run it on your own extracted files:

```sh
g++ -std=c++17 -w src/test.cpp src/core.cpp src/names.cpp src/anim.cpp src/scenefile.cpp src/tex_write.cpp third/bc7enc.c -lpthread -o test
./test *.d3dmesh *.skl *.prop *.d3dtx *.anm *.chore *.ptable *.scene
```

The model test exports each mesh to all four formats, reads it back and compares the result:

```sh
gcc -O2 -w -c third/ufbx.c -o ufbx.o
g++ -std=c++17 -w src/test_model.cpp src/model_in.cpp src/model_out.cpp src/core.cpp src/names.cpp third/pugixml.cpp ufbx.o -o test_model
mkdir -p out
./test_model out skeleton.skl mesh.d3dmesh
```

### Source layout

| Path | Contents |
| --- | --- |
| `src/core.*` | Reading and writing game files |
| `src/anim.*`, `src/anim_ui.cpp` | Animations, chores and phoneme tables, and their windows |
| `src/scenefile.*`, `src/scene_ui.cpp` | Scenes: file format, placement, agent list and markers |
| `src/tex_write.*`, `src/tex_ui.cpp` | Texture writing and the Textures window |
| `src/model*` | FBX, DAE, glTF, GLB and PMX |
| `src/render.*`, `src/shaders.cpp` | Drawing and the built-in shaders |
| `src/scene.cpp` | Open files, asset lookup, posing, undo |
| `src/ui.cpp`, `src/main.cpp` | Windows, panels and startup |
| `imgui/`, `stb/`, `third/` | Included libraries |

## Credits

**File formats and names**

- [d3dmesh-to-gltf](https://github.com/sassy-or-clement/d3dmesh-to-gltf) by sassy-or-clement and Random Talking Bush (MIT)
- [TelltaleToolLib](https://github.com/LucasSaragosa/TelltaleToolLib) by Lucas Saragosa (Apache 2.0)
- [Telltale-Editor](https://github.com/Telltale-Modding-Group/Telltale-Editor) by the Telltale Modding Group (Apache 2.0)
- [TelltaleHydra](https://github.com/asilz/TelltaleHydra) by Asil Zogby (MIT), for the compressed animation keys
- [Telltale-D3DMesh-Addon](https://github.com/Lilothestitch16/Telltale-D3DMesh-Addon) format notes, for corrections to those keys

**Libraries**

- [Dear ImGui](https://github.com/ocornut/imgui) (MIT)
- [ufbx](https://github.com/ufbx/ufbx) (MIT)
- [cgltf](https://github.com/jkuhlmann/cgltf) (MIT)
- [bc7enc](https://github.com/richgel999/bc7enc) by Richard Geldreich (MIT)
- [pugixml](https://github.com/zeux/pugixml) (MIT)
- [stb](https://github.com/nothings/stb) (public domain or MIT)

The full licence texts are in the `licenses` folder.

## Disclaimer

This is an unofficial fan project. It is not affiliated with or endorsed by Telltale Games or Skybound. The Walking Dead and its characters belong to their respective owners, and no game files are included.
