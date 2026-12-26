# Third-party software

## Bend Studio's screen space shadows

- Project: https://www.bendstudio.com/blog/inside-bend-screen-space-shadows/
- Copyright 2023 Sony Interactive Entertainment
- License: Apache License 2.0 ([src/bend/LICENSE.txt](src/bend/LICENSE.txt), in the release archive `install/Bend-Studio-SSS-LICENSE.txt`)

Changed copies are in `src/bend/`: `bend_sss_fcs.hlsli` (from `bend_sss_gpu.h`: Direct3D 11, rules for hanging cloth and thin blockers), `bend_list.h` and `bend_setup.hlsl` (from `bend_sss_cpu.h`: runs on the graphics card). Bend Studio and Sony Interactive Entertainment have nothing to do with this mod.

## Ultimate ASI Loader

- Project: https://github.com/ThirteenAG/Ultimate-ASI-Loader
- Author: ThirteenAG
- Version: 10.0.2, x64 (`dinput8.dll` from `Ultimate-ASI-Loader-NoPDB_x64.zip`, sha256 `57ec56390c92a18b82f58855e63c93985e254d1e29d5f75cbc28dc08f96c8a12`)
- License: MIT

It is not stored in this repository. The release archive ships it as `install/version.dll` (the Windows installer also copies it as `dinput8.dll`), together with its license as `install/Ultimate-ASI-Loader-LICENSE.txt`.
