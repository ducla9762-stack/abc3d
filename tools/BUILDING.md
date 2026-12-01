# Building and packaging ABC3D

Install Visual Studio 2022's Desktop development with C++ workload (v143 and a
Windows SDK), CMake 3.27 or newer on PATH, Git, Qt 6.11.2 MSVC 2022 64-bit, and
Qt Visual Studio Tools. Register the Qt kit as `6.11.2_msvc2022_64`.

Open `ABC3D.sln` and build Debug or Release x64. The first build runs CMake to
download CGAL and its dependencies through vcpkg. CMake fetches and bootstraps a
private vcpkg checkout under `out/tools`. Package versions are pinned in `vcpkg.json`.
The first build needs internet access and can take over 20 minutes. Subsequent
builds reuse the installed dependencies under `out/dependencies`.

To restore and verify CGAL separately:

```powershell
powershell -ExecutionPolicy Bypass -File tools\build-cgal.ps1 -Configuration Release
```

CMake requires CGAL and links its imported target for the geometry tests too:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -T v143
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

To create the portable folder and installer:

```powershell
powershell -ExecutionPolicy Bypass -File tools\package.ps1
```

Install Inno Setup 6 to compile the installer, or pass `-SkipInstaller` to create
only the portable folder. For a different Qt location, pass `-QtDir <kit path>`;
when building in Visual Studio, also configure the project's Qt installation and
set `QTDIR` to the kit directory.

The portable folder at `out/package/ABC3D` includes CGAL's runtime dependencies,
their license notices, Qt and gamepad DLLs/plugins, the Visual C++ runtime, and
assets. Packaging executes `ABC3D.exe --check-cgal` with developer directories
removed from PATH to verify skeleton construction and polygon insetting. A build
without CGAL, or with missing runtime DLLs, cannot pass this check. This check also
runs when packaging with `-SkipBuild`.

End users only run the installer. They do not need CMake, CGAL, Boost, GMP, MPFR,
Qt, Visual Studio, or internet access. A GPU/driver supporting the app's OpenGL
requirements is still necessary.
