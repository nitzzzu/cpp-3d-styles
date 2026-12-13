# Prâslea cel voinic şi merele de aur

*Prâslea the Brave and the Golden Apples*, a horror short after the Romanian fairy tale by **Petre Ispirescu**.

An emperor's apple tree bears golden apples, and every year something steals them in the night. The two elder sons keep watch and fall asleep. Prâslea, the youngest, drives two stakes into the ground and sits between them, so his chin hits one stake if he nods forward and his head hits the other if it drops back. While he dozes, something comes closer across the garden. The crickets stop. The lamp dies. In the tree, two eyes open. He shoots three arrows, and the third draws a scream. At a grey dawn he follows the trail of blood to the edge of a pit with no bottom, and something down there is breathing.

**11 shots · 2,496 frames · 24 fps · 1:44 · stereo**

The garden, the tree, Prâslea, the zmeu, the arrows, the lamp and the abyss are signed-distance shapes, sphere-traced in a GLSL fragment shader. C++ supplies everything else: the story, the cut, cameras, the performance and the soundtrack. [state.cpp](src/state.cpp) poses every character for every frame and writes the result as a data texture that the shader reads. The drone, heartbeat, knocks, whispers, stinger, bow, scream, crows and the breathing pit are synthesised in [sound.cpp](src/sound.cpp). There is no footage, no photographs, no samples and no downloaded models. Captions give Ispirescu's Romanian with an English line beneath.

## Make the film

You need a C++20 compiler, Node 18 or later with Playwright (`npm i -g playwright && npx playwright install chromium`), and FFmpeg with libx264 and AAC. Run these from this directory.

```sh
sh tools/build.sh                         # compile and write out/gpu/* (scene data) and out/sound.wav
node tools/print.mjs                      # the whole film at 1920x1080, 2x2 supersampled -> out/prints/praslea-1920.mp4
node tools/print.mjs --shot 04            # one shot, with its stretch of the soundtrack
node tools/print.mjs --still 800,1330     # frames as PNGs in out/stills/
node tools/print.mjs --width 960 --ss 1   # a quick draft
```

`print.mjs` opens Chrome with GPU rendering, so the frames are drawn on your graphics card. On a machine without one, add `--software`: it is correct but takes about a minute per small frame. To scrub through the film interactively, serve this directory (for example `python3 -m http.server`) and open `gpu/index.html?w=960`.

## Where things are

| Moment | Start here |
| --- | --- |
| The cut, cameras, lighting, captions and every performance curve | [shots.h](src/shots.h) |
| Prâslea's skeleton, pose and bow | [hero.h](src/hero.h) |
| The tree, the golden apples, the watch post, the zmeu and the blood trail | [world.h](src/world.h) |
| What the shader is given each frame | [state.cpp](src/state.cpp) |
| Every shape, the moon, the lamp, the eyes, fog, gold and the pit | [scene.frag](gpu/scene.frag) |
| Bloom, horror grade, grain, letterbox and captions | [film.js](gpu/film.js) |
| The soundtrack | [sound.cpp](src/sound.cpp) |

The story is condensed from the opening of Ispirescu's tale. The descent into the underworld that follows is left for another night.
