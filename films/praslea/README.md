# Prâslea cel voinic şi merele de aur

*Prâslea the Brave and the Golden Apples*, from the Romanian fairy tale by **Petre Ispirescu**.

An emperor's apple tree bears golden apples, and every year something steals them in the night. The two elder sons keep watch and fall asleep. Prâslea, the youngest, drives two stakes into the ground and sits between them, so his chin hits one stake if he nods forward and his head hits the other if it drops back. Near dawn something rustles in the tree. He shoots three arrows. The third draws a groan, and then dead silence. In the morning there is a trail of blood, and Prâslea follows it.

**11 shots · 2,328 frames · 24 fps · 1:37 · stereo**

The garden, the tree, Prâslea, the zmeu, the arrows, the lamp and the dawn are all signed-distance shapes, sphere-traced on the CPU in C++. The flute, drone, crickets, knocks, bow and groan are synthesised in [sound.cpp](src/sound.cpp). There is no footage, no photographs, no samples and no downloaded models. Captions give Ispirescu's Romanian with an English line beneath.

## Make the film

You need a C++20 compiler, FreeType (`pkg-config freetype2`), FFmpeg with libx264 and AAC, and Python 3.9 or later. Run these from this directory.

```sh
python3 tools/make.py --list                  # shots and frame ranges
python3 tools/make.py --still 750             # one frame -> out/stills/f750.png
python3 tools/make.py --shot 04 --width 480   # the stakes scene, picture only, quick
python3 tools/make.py --width 960             # every shot, the soundtrack and out/praslea-960.mp4
```

At 960×540 a frame takes about 4 s on four cores. Finished shots stay in `out/shots/`, so an interrupted print picks up where it stopped. Set `CAM=px,py,pz,tx,ty,tz,fov` to look at any frame from another camera.

## Where things are

| Moment | Start here |
| --- | --- |
| The cut, cameras, captions and every performance curve | [shots.h](src/shots.h) |
| Prâslea's skeleton, face, căciulă, shirt and bow | [hero.h](src/hero.h) |
| The tree, the golden apples, the watch post, the zmeu and the blood trail | [world.h](src/world.h) |
| Moonlight, the lamp, dawn, mist, gold and the iris | [render.cpp](src/render.cpp) |
| Bloom, grade, grain and caption type | [post.h](src/post.h) · [type.h](src/type.h) |
| Crickets, knocks, bow, groan, birds and the doina | [sound.cpp](src/sound.cpp) |

The story is condensed from the opening of Ispirescu's tale (*Prâslea cel voinic şi merele de aur*). The underworld journey that follows is left for another night.
