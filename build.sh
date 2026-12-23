#!/bin/sh
# Cross-build on Linux (or run in MSYS2) with MinGW-w64 posix threads. Needs ./imgui (docking branch) and ./stb.
set -e; cd "$(dirname "$0")"; mkdir -p obj; P=${P-x86_64-w64-mingw32-}; CXX="${P}g++-posix"; command -v "$CXX" >/dev/null || CXX="${P}g++"
F="-std=c++17 -O2 -w -DNDEBUG -DUNICODE -D_UNICODE -DNOMINMAX -D_WIN32_WINNT=0x0A00 -Iimgui"
for f in src/core.cpp src/names.cpp src/anim.cpp src/anim_ui.cpp src/scenefile.cpp src/scene_ui.cpp src/tex_ui.cpp src/tex_write.cpp third/bc7enc.c src/model_in.cpp src/model_out.cpp src/model_pmx.cpp third/ufbx.c third/pugixml.cpp src/render.cpp src/shaders.cpp src/scene.cpp src/ui.cpp src/main.cpp imgui/imgui.cpp imgui/imgui_draw.cpp imgui/imgui_tables.cpp imgui/imgui_widgets.cpp imgui/misc/cpp/imgui_stdlib.cpp imgui/backends/imgui_impl_win32.cpp imgui/backends/imgui_impl_opengl3.cpp; do o=obj/$(basename "$f" | sed "s/\.[a-z]*$//").o; if [ ! -f "$o" ] || [ -n "$(find "$f" src -newer "$o" \( -name '*.h' -o -name '*.inc' -o -path "$f" \) | head -1)" ]; then echo "$f"; $CXX $F -c "$f" -o "$o"; fi; done
${P}windres res/app.rc -O coff -o obj/res.o
$CXX -municode -mwindows -static -s obj/*.o -o TelltaleD3DMeshStudio.exe -lopengl32 -lgdi32 -ldwmapi -limm32 -lcomdlg32 -lole32 -lshell32 -luuid
