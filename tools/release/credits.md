# Silic2 · Crystal · Local playtest build

The game includes original Silic2 gameplay, maps, procedural characters, HUD,
effects, shaders, generated first-person geometry and offline synthesized audio.
The eye emblem is generated from the project source at packaging time.

The Crystal spire is a locally fitted model derived from the project's existing
Tripo generation. Model source records are maintained in res/models/tripo/forest
and docs/forest-crystal-arena.md. The slate derives from the project's existing
generated artwork documented in res/models/forest_arena/slate-texture.md.
This build is for local evaluation. It makes no grant of redistribution rights.

Runtime libraries and notices in this directory

- GLFW 3.4, statically linked. See glfw.txt and https://www.glfw.org/
- GLM (MIT option). See glm-1.0.2.txt from
  https://github.com/g-truc/glm/blob/1.0.2/copying.txt
- OpenGL loader generated with glad. See glad-0.1.36.txt from
  https://github.com/Dav1dde/glad/blob/v0.1.36/LICENSE and KHR.txt for the Khronos header.
- stb_image (MIT option). See stb_image.txt from include/stb/stb_image.h.
- miniaudio 0.11.25 (MIT-0 option). See miniaudio.txt from the vendored dependency.
