# Third-party notices

The [MIT license](LICENSE) covers the original raylib-bl code. The following notices cover the raymath port, adapted examples, example assets and components used to build `libraylib_bl.a` on Linux and `raylib_bl.lib` on Windows. Keep the applicable notices with redistributions, including applications that statically link the library. Retain the original license headers when redistributing sources.

This package includes the unmodified [source tree](vendor/raylib/src) and [license](vendor/raylib/LICENSE) from [raylib 6.2](https://github.com/raysan5/raylib/tree/02566453880e06bec97f5b8160fa6fe1e98397ca). Bundled dependencies, including those under [src/external](vendor/raylib/src/external), retain their own licenses and copyright notices. The build applies [backend-specific patches](native/compat/6.2/README.md) to private copies. The resulting library is a modified build, not an official raylib binary. Compiled archives are not bundled. Blood and system libraries are installed separately. For programs you distribute, also review the notices supplied with your toolchain, runtime and other dependencies.

## raymath — zlib/libpng

The [Blood math sources](src/math) include an altered port of [raymath v2.0 from raylib 6.2](https://github.com/raysan5/raylib/blob/02566453880e06bec97f5b8160fa6fe1e98397ca/src/raymath.h), not the original implementation.

```text
Copyright (c) 2015-2026 Ramon Santamaria (@raysan5)

This software is provided "as-is", without any express or implied warranty. In no event
will the authors be held liable for any damages arising from the use of this software.

Permission is granted to anyone to use this software for any purpose, including commercial
applications, and to alter it and redistribute it freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not claim that you
  wrote the original software. If you use this software in a product, an acknowledgment
  in the product documentation would be appreciated but is not required.

  2. Altered source versions must be plainly marked as such, and must not be misrepresented
  as being the original software.

  3. This notice may not be removed or altered from any source distribution.
```

## raylib and examples — zlib/libpng

[Basic window](examples/basic_window.blood) and [keyboard input](examples/input_keys.blood) are Blood adaptations of `core_basic_window.c` and `core_input_keys.c`, respectively. The original keyboard example is Copyright (c) 2014-2025 Ramon Santamaria (@raysan5). The basic window example carries the notice below.

The build modifies raylib modules, including the desktop integration and `rlgl`. The private [compatibility helpers](native/compat/6.2) adapt raylib 6.2 collision, skinning, instancing, font, image, texture, cursor and WAV code under the same zlib/libpng terms. They are not unmodified upstream sources. The build uses `raymath`, `rcamera`, `rgestures`, `rltexgpu` and `rprand` under the same terms. Additional credits include Ahmad Fatoum and Ramon Santamaria (config, 2018-2026), Christoph Wagner and Ramon Santamaria (rcamera, 2022-2026), Ramon Santamaria (rprand, 2023) and the raylib contributors.

```text
Copyright (c) 2013-2026 Ramon Santamaria (@raysan5)

This software is provided "as-is", without any express or implied warranty. In no event
will the authors be held liable for any damages arising from the use of this software.

Permission is granted to anyone to use this software for any purpose, including commercial
applications, and to alter it and redistribute it freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not claim that you
  wrote the original software. If you use this software in a product, an acknowledgment
  in the product documentation would be appreciated but is not required.

  2. Altered source versions must be plainly marked as such, and must not be misrepresented
  as being the original software.

  3. This notice may not be removed or altered from any source distribution.
```

## GLFW — zlib/libpng

The windowed backends use raylib’s bundled GLFW with changes to input, window management and file drops. Individual source files also credit Torsten Walluhn (2012), Jonas Ådahl (2014), Google Inc. (2016) and Camilla Löwy (2021, 2022). The X11 keysym conversion is based on work by Markus G. Kuhn.

```text
Copyright (c) 2002-2006 Marcus Geelnard

Copyright (c) 2006-2019 Camilla Löwy

This software is provided 'as-is', without any express or implied
warranty. In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would
   be appreciated but is not required.

2. Altered source versions must be plainly marked as such, and must not
   be misrepresented as being the original software.

3. This notice may not be removed or altered from any source
   distribution.
```

### Gamepad mappings

GLFW’s `mappings.h` includes mappings from SDL_GameControllerDB:

```text
Simple DirectMedia Layer
Copyright (C) 1997-2013 Sam Lantinga <slouken@libsdl.org>

This software is provided 'as-is', without any express or implied warranty.
In no event will the authors be held liable for any damages arising from the
use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would
   be appreciated but is not required.

2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.

3. This notice may not be removed or altered from any source distribution.
```

## Windows directory access

Windows builds use [dirent.h](vendor/raylib/src/external/dirent.h) for directory access.

```text
Copyright Kevlin Henney, 1997, 2003. All rights reserved.

Permission to use, copy, modify, and distribute this software and its
documentation for any purpose is hereby granted without fee, provided
that this copyright and permissions notice appear in all copies and
derivatives.

This software is supplied "as is" without express or implied warranty.

But that said, if there are any problems please get in touch.
```

## OpenGL loading

The source package includes [glad_gles2.h](vendor/raylib/src/external/glad_gles2.h), a generated OpenGL ES loader marked `(WTFPL OR CC0-1.0) AND Apache-2.0`. Keep the [Apache License 2.0](vendor/raylib/Apache-2.0.txt) with redistributions of this header. The supported backends do not compile it.

The desktop build uses the loader generated by glad in `glad.h`, including the Khronos platform definitions:

```text
Copyright (c) 2008-2018 The Khronos Group Inc.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and/or associated documentation files (the
"Materials"), to deal in the Materials without restriction, including
without limitation the rights to use, copy, modify, merge, publish,
distribute, sublicense, and/or sell copies of the Materials, and to
permit persons to whom the Materials are furnished to do so, subject to
the following conditions:

The above copyright notice and this permission notice shall be included
in all copies or substantial portions of the Materials.

THE MATERIALS ARE PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
MATERIALS OR THE USE OR OTHER DEALINGS IN THE MATERIALS.
```

## Wayland protocols

Wayland and combined desktop builds generate client code from these nine XML files in GLFW’s `deps/wayland` directory. All nine carry the same permission and warranty terms.

```text
fractional-scale-v1.xml
Copyright © 2022 Kenny Levinsen

idle-inhibit-unstable-v1.xml
Copyright © 2015 Samsung Electronics Co., Ltd

pointer-constraints-unstable-v1.xml
Copyright © 2014      Jonas Ådahl
Copyright © 2015      Red Hat Inc.

relative-pointer-unstable-v1.xml
Copyright © 2014      Jonas Ådahl
Copyright © 2015      Red Hat Inc.

viewporter.xml
Copyright © 2013-2016 Collabora, Ltd.

wayland.xml
Copyright © 2008-2011 Kristian Høgsberg
Copyright © 2010-2011 Intel Corporation
Copyright © 2012-2013 Collabora, Ltd.

xdg-activation-v1.xml
Copyright © 2020 Aleix Pol Gonzalez <aleixpol@kde.org>
Copyright © 2020 Carlos Garnacho <carlosg@gnome.org>

xdg-decoration-unstable-v1.xml
Copyright © 2018 Simon Ser

xdg-shell.xml
Copyright © 2008-2013 Kristian Høgsberg
Copyright © 2013      Rafael Antognolli
Copyright © 2013      Jasper St. Pierre
Copyright © 2010-2013 Intel Corporation
Copyright © 2015-2017 Samsung Electronics Co., Ltd
Copyright © 2015-2017 Red Hat Inc.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice (including the next
paragraph) shall be included in all copies or substantial portions of the
Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
DEALINGS IN THE SOFTWARE.
```

## MIT components

The following notices share the MIT terms below. For dual-licensed libraries these are the MIT alternative. The build patches `cgltf`, `par_shapes`, `rlsw` and `stb_image`.

```text
cgltf: Copyright (c) 2018-2021 Johannes Kuhlmann
jsmn (in cgltf): Copyright (c) 2010 Serge A. Zaitsev
par_shapes: Copyright (c) 2019 Philip Rideout
qoi: Copyright (c) 2021, Dominic Szablewski - https://phoboslab.org
rlsw (memory backend): Copyright (c) 2025-2026 Le Juez Victor (@Bigfoot71), reviewed by Ramon Santamaria (@raysan5)
sdefl and sinfl: Copyright (c) 2020-2023 Micha Mettke
stb_image, stb_image_resize2, stb_image_write, stb_perlin, stb_rect_pack,
stb_truetype and stb_vorbis: Copyright (c) 2017 Sean Barrett

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## Audio libraries — MIT No Attribution

The build patches `miniaudio` and uses `dr_flac`, `dr_mp3` and `dr_wav`. These are the MIT-0 terms offered alongside the public-domain alternative:

```text
miniaudio: Copyright 2026 David Reid
dr_flac, dr_mp3, dr_wav: Copyright 2023 David Reid

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
of the Software, and to permit persons to whom the Software is furnished to do
so.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## Example assets

### Comfortaa Bold

[Comfortaa Bold 3.105](examples/assets/comfortaa/Comfortaa-Bold.otf) is distributed unmodified. Copyright 2011 The Comfortaa Project Authors (https://github.com/alexeiva/comfortaa), with Reserved Font Name "Comfortaa". Keep the [SIL Open Font License 1.1](examples/assets/comfortaa/OFL.txt) with the font.

### Audio Lab

[The ten-second loop](examples/assets/bach-bwv846.ogg) is a new rendering of bars 1–3 of Johann Sebastian Bach’s Prelude in C major, BWV 846, from *The Well-Tempered Clavier*, Book I. The score is from the public-domain Bach-Gesellschaft edition, vol. XIV, edited by Franz Kroll (Leipzig, 1866). It was rendered with FluidSynth and the FluidR3 GM piano. Neither the synthesizer nor the SoundFont is bundled. The following notice is for Frank Wen’s FluidR3 SoundFont:

```text
Copyright (c) 2000-2002, 2008 Frank Wen <getfrank@gmail.com>

Permission is hereby granted, free of charge, to any person
obtaining a copy of this software and associated documentation
files (the "Software"), to deal in the Software without
restriction, including without limitation the rights to use,
copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following
conditions:

The above copyright notice and this permission notice shall be
included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES
OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
OTHER DEALINGS IN THE SOFTWARE.
```
