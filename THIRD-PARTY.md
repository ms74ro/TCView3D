# Third-party software

The source code of this plugin is under the MIT License (see `LICENSE`).

## Open CASCADE Technology (OCCT) 8.0.1
Statically linked into the 64-bit plugin (`View3D.wlx64`) for STEP import.
The 32-bit `View3D.wlx` does not contain it.

- License: GNU LGPL 2.1 (`LICENSE_LGPL_21.txt`) with the Open CASCADE exception (`OCCT_LGPL_EXCEPTION.txt`)
- Source: https://github.com/Open-Cascade-SAS/OCCT (tag V8_0_1), built with vcpkg, triplet `x64-windows-static`
- Copyright (c) OPEN CASCADE SAS

To relink the plugin with a modified OCCT: build your OCCT as static libraries, set `OCC` in `build.bat`
to its location and run `build.bat`.
