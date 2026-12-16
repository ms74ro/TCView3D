# ms74ro.View3D — Total Commander Lister plugin (STL, 3MF)

Select a `.stl` or `.3mf` file in Total Commander and press **F3** (or Ctrl+Q for the quick view panel).

Supported: binary and ASCII STL; 3MF (core spec: meshes, components, build items with transforms); STEP/STP (AP203/214/242 via OpenCascade, 64-bit plugin only).
Colors: 3MF base materials and color groups (per triangle and per vertex), STEP face/part colors incl. assemblies. Uncolored models use a default blue-grey. Smooth shading with a 40 degree crease angle (sharp edges stay sharp).

## Install
Open the zip in Total Commander (double-click) and confirm the installation, or copy
`View3D.wlx64` (64-bit TC) / `View3D.wlx` (32-bit TC) manually and add it under
Configuration -> Options -> Plugins -> Lister plugins -> Configure.

## Ctrl+Q shows text instead of the model (3MF)
Total Commander itself shows a `.txt` / readme found inside ZIP-type files in Quick View (e.g. Bambu Studio 3MF with `brim_ear_points.txt`), without asking any plugin.
Fix:
1. Total Commander menu **Configuration -> Change Settings Files Directly**.
2. In `wincmd.ini`, under `[Configuration]`, add the line `QuickViewUnzipReadMe=0`.
3. Save and restart Total Commander.

Side effect: Ctrl+Q on a ZIP archive no longer shows the readme inside it.

## Controls
Buttons in the top-right corner of the view: Iso / Front / Top / Right (preset views), Solid-Edges-Wire, Smooth-Flat, Fit.
In the Quick View panel (Ctrl+Q) the plugin never takes the keyboard focus, so arrow keys keep moving through the file list; use the buttons and the mouse there.
### Mouse (F3 Lister and Quick View)

| Input | Action |
|---|---|
| Left drag | rotate (Z-up turntable) |
| Right/middle drag | pan |
| Wheel | zoom |
| Double-click | reset view |

### Keyboard (F3 Lister only, **not** in Quick View)

| Key | Action |
|---|---|
| Arrow keys | rotate in steps |
| `+` / `-` | zoom |
| `W` | cycle solid / solid + edges / wireframe |
| `S` | toggle smooth / flat shading |
| `F`, Home | reset view |
| Esc, N, P ... | passed to Lister (close, next/previous file) |

No DLLs needed: OpenCascade 8.0.1 is linked statically (x64), own inflate for 3MF, OpenGL 1.x.
The 32-bit `View3D.wlx` handles STL and 3MF only.
Build: `build.bat` (Visual Studio 2022; OpenCascade from vcpkg: `vcpkg install opencascade:x64-windows-static`).

## License
MIT (see `LICENSE`). The 64-bit plugin includes Open CASCADE Technology under LGPL 2.1 with exception (see `THIRD-PARTY.md`).
