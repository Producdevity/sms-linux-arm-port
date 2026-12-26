# Super Mario Sunshine Linux ARM

A native Linux AArch64 port of Super Mario Sunshine for handhelds that run
[PortMaster](https://portmaster.games). It is built from
[sms-english](https://github.com/chasem-dev/sms-english), the decompilation of the GameCube game, with
platform code from [sms-pc-port](https://github.com/chasem-dev/sms-pc-port), and runs on
[Starlet](https://github.com/Producdevity/starlet), a GameCube and Wii compatibility layer.

<p align="center"><img src="docs/screenshot.jpg" alt="Super Mario Sunshine running on a handheld" width="480"></p>

No game data is included. You need your own Super Mario Sunshine disc (USA, game ID `GMSE01`) as an ISO,
GCM, RVZ or WIA image. Installation and controls are in the
[package README](packaging/ports/sunshine/README.md).

This is an unofficial fan project, not affiliated with Nintendo.

## Status

Playable. The game's own frame rate is 30 fps, and most areas run close to it on handhelds with the
Allwinner H700. Bianco Hills and Noki Bay are slower. The
[release notes](https://github.com/Producdevity/sms-linux-arm-port/releases) list frame rates, tested
devices and known issues.

## Layout

- `third_party/sms`: the decompilation, pinned and never edited.
- `third_party/sms-pc-port`: sms-pc-port, pinned. The build uses its platform code and decompilation
  patches.
- `third_party/starlet`: Starlet, pinned.
- `third_party/sbc-port-overlay`: the
  [overlay menu](https://github.com/Producdevity/sbc-port-overlay), pinned.
- `patches/sms`: the port's changes to the decompilation. `series` lists sms-pc-port's patches first,
  then the port's own.
- `tools/prepare_sms.py`: copies the decompilation into the build tree and applies the patches.
- `src/platform`: memory, audio DSP and the SDK calls that Starlet doesn't provide.
- `src/graphics`: GX support code.
- `src/compat`: SDK structure layout checks and compatibility headers.
- `src/application`: the executable.
- `src/setup`: `sunshine-setup`, which extracts the disc image on the first launch.
- `packaging/ports/sunshine`, `tools/package-portmaster.sh`: the PortMaster package.

## Build

Requirements: CMake 3.24+, Ninja, Python 3.9+, Clang and LLD with `llvm-objcopy`, and an AArch64 sysroot
with SDL2 and OpenGL ES 3.1.

```sh
git clone --recurse-submodules https://github.com/Producdevity/sms-linux-arm-port.git
cd sms-linux-arm-port
cmake -S . -B build/aarch64 -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DCMAKE_TOOLCHAIN_FILE=cmake/aarch64-linux.cmake -DSMS_SYSROOT=/path/to/sysroot \
    -DSMS_CLANG=/path/to/clang -DSMS_CLANGXX=/path/to/clang++ -DSMS_LLD=/path/to/ld.lld -DSMS_GLES=ON
cmake --build build/aarch64 --target sunshine sunshine-setup
```

If `llvm-objcopy` is not on `PATH` (Homebrew's LLVM on a Mac), set `LLVM_BIN` to its directory before you
configure.

### Tests

The host tests need no game data:

```sh
cmake -S tests -B build/host-tests && cmake --build build/host-tests && ctest --test-dir build/host-tests
```

### Profile-guided optimization

Releases are PGO builds:

1. Build an instrumented binary with `-DSMS_PROFILE_GENERATE=ON
   -DSMS_PROFILE_RUNTIME=.../libclang_rt.profile-aarch64.a`.
2. Run it on a device with `LLVM_PROFILE_FILE=/tmp/NAME.profraw`. The binary writes the profile when
   `SMS_RUN_SECONDS` is over or the frontend closes it.
3. Merge the files with `llvm-profdata merge -o FILE.profdata`.
4. Build the release with `-DSMS_PROFILE_USE=FILE.profdata`.

Keep the profile out of the repository. Record a new one when the sources change.

### Development options

| Option | Effect |
|--|--|
| `-DSMS_STARLET_DIR=DIR` | Build against another Starlet checkout. |
| `-DSMS_DECOMP_DIR=DIR` | Build a decompilation working tree instead of the pinned one. |

## Package

```sh
tools/package-portmaster.sh build/aarch64 dist
```

The script writes the port folder `dist/sunshine` and `dist/sunshine.zip`. It needs `screenshot.jpg` and
`cover.jpg` (640x480) in `packaging/ports/sunshine`. They are captures of the game and stay out of the
repository.

It ships `packaging/ports/sunshine/sunshine/programs.list`, the shaders to prepare on the first launch.
`PROGRAM_LIST=FILE` ships another list.

`tools/assets/GMSE01-gamedata.sha1` lists the SHA-1 of every file `sunshine-setup` extracts. Setup rejects
a file that differs.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

GNU General Public License v3.0; see [LICENSE](LICENSE). The decompilation is CC0-1.0, sms-pc-port and
sbc-port-overlay are MIT, Starlet is GPL-3.0 and Zstandard is BSD; see the
[third-party notices](THIRD_PARTY_NOTICES.md).
