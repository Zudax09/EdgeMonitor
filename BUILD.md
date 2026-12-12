# Building EdgeMonitor

Build with LLVM-MinGW 20261202 for x86_64 UCRT. The build script looks for the cross-compiler and resource compiler on PATH. Set CXX and WINDRES to use another installation. Run ./build.sh from this source folder. It produces package/EdgeMonitor.exe. Keep the driver folder from the distribution beside the executable when running setup.

The package includes the runtime notices in `licenses/llvm-mingw/`. They are verbatim copies from the pinned LLVM-MinGW archive. The `COPYING*` files come from `x86_64-w64-mingw32/share/mingw32/` and `LLVM-LICENSE.txt` is the archive’s top-level `LICENSE.TXT`. Refresh these files when updating the toolchain.

The upstream x64 driver archive is VirtualDisplayDriver-x64.Driver.Only.zip from release 26.12.3. Its published SHA-256 is 9238068c6288e05445381e7bfb111d71e1a554d44f5f9293d5156d181c83c066.

Run the portable geometry tests with a C++20 compiler.

```sh
c++ -std=c++20 tests/layout.cpp -o build/layout-test
./build/layout-test
```

The Windows controller fixture uses simulated display and capture backends and real Win32 windows and settings storage.

```sh
x86_64-w64-mingw32-clang++ -std=c++20 -static -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 tests/navigation.cpp -o build/navigation-test.exe -lshell32 -luser32 -lgdi32 -lole32 -luuid -lwtsapi32 -lruntimeobject -lkernel32
```

Run `navigation-test.exe` on a disposable Windows desktop. The fixture simulates pointer movement and confinement. It exercises calibrated crossings, focus changes, shared edges, rapid reversals and monitor reconnection. The separate `tests/smoke.cpp` test uses real input on a desktop without the virtual driver. It dismisses first-run setup and checks the controls menu and clean exit.

## Package and publish

Run `python3 scripts/package.py` from the repository root after building. The packager verifies the upstream driver files and bundles the executable, source, demo launcher, setup guide and runtime notices. It writes the Windows ZIP and SHA-256 file to `docs/downloads/`. The extracted ZIP contains the app build scripts. Packaging and site publishing use the full repository.

Before tagging, compare the packaged files with a clean build and run the extracted demo on Windows. Verify the color result, return to Home and saved page assignments. Attach the same ZIP and checksum to the GitHub release and check both public downloads against the local checksum.

The static product site lives in `docs/`. Preview it with `python3 -m http.server --directory docs`. On GitHub, select **GitHub Actions** under **Settings → Pages**. The Pages workflow publishes from the default branch. The separate build workflow produces a portable ZIP and runs the geometry and Windows controller fixtures.

The desktop and ZIP were exercised on a Windows 11 three-panel desk. See the repository release notes for measured results. A fresh driver install on a second PC remains untested.
